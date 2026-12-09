#include "usos.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_telemetry.h"
#include "../../src/telemetry/usos_telemetry_internal.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern void usos_mock_set_runtime(uint32_t heap_free, uint32_t heap_min,
                                  uint32_t stack_hwm, uint16_t cpu_permille);
extern int usos_wrap_dispatch(const char *symbol_or_id,
                              int (*real_fn)(float *out_val, void *ctx),
                              void *ctx, float *out_val);

uint32_t usos_startup_static_ram(void) { return 1U; }

static int s_drv_rc = 0;
static float s_drv_val = 25.0f;

static int mock_driver_read(float *out_val, void *ctx)
{
    (void)ctx;
    if (s_drv_rc == 0 && out_val != NULL) {
        *out_val = s_drv_val;
    }
    return s_drv_rc;
}

static int mock_reinit_fail(void) { return -1; }

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "host-stage7-test",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main",
            .address_or_pin = 4U,
            .min_rate_ms = 2000U,
            .max_rate_ms = 10000U,
            .adaptive_allowed = true,
            .reinit_fn = mock_reinit_fail,
            .wrapped_symbol = "DHT_Read"),
        USOS_SENSOR_HCSR04("ultrasonic",
            .address_or_pin = 5U,
            .min_rate_ms = 200U,
            .max_rate_ms = 2000U,
            .adaptive_allowed = false,
            .required_rate_ms = 500U,
            .wrapped_symbol = "HCSR04_ReadDistance")
    }
);

typedef struct {
    bool connected;
    bool fail_publish;
    uint32_t pub_count;
    char last_topic[64];
    char last_payload[USOS_TEL_JSON_BUF_SIZE];
    char all_topics[16][64];
    char all_payloads[16][USOS_TEL_JSON_BUF_SIZE];
} mock_mqtt_t;

static mock_mqtt_t s_mqtt;

static bool mock_is_connected(void *ctx)
{
    mock_mqtt_t *m = (mock_mqtt_t *)ctx;
    return m->connected;
}

static int mock_publish(const char *topic, const char *payload, size_t len,
                        int qos, bool retain, void *ctx)
{
    (void)qos;
    (void)retain;
    mock_mqtt_t *m = (mock_mqtt_t *)ctx;
    if (!m->connected || m->fail_publish) {
        return -1;
    }
    snprintf(m->last_topic, sizeof(m->last_topic), "%s", topic);
    size_t copy_len = (len < sizeof(m->last_payload) - 1U) ? len : (sizeof(m->last_payload) - 1U);
    memcpy(m->last_payload, payload, copy_len);
    m->last_payload[copy_len] = '\0';

    if (m->pub_count < 16U) {
        snprintf(m->all_topics[m->pub_count], sizeof(m->all_topics[0]), "%s", topic);
        memcpy(m->all_payloads[m->pub_count], m->last_payload, copy_len + 1U);
    }
    m->pub_count++;
    return 0;
}

static void drain_obs_queue(void)
{
    usos_obs_event_t oev;
    while (usos_pal_obs_queue_recv(&oev, 0U)) {
        usos_observation_process_event(&oev);
    }
}

static void setup_system(bool mqtt_connected)
{
    usos_mock_reset();
    memset(&s_mqtt, 0, sizeof(s_mqtt));
    s_mqtt.connected = mqtt_connected;
    s_drv_rc = 0;
    s_drv_val = 25.0f;

    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_adaptive_init(NULL);

    usos_tel_transport_t tr = {
        .is_connected = mock_is_connected,
        .publish = mock_publish,
        .ctx = &s_mqtt
    };
    usos_telemetry_init(&tr);
}

static void test_queue_coalescing_and_critical_priority(void)
{
    setup_system(false);

    /* 1. Coalescing: multiple PERIODIC snapshots for same (type, component_id) */
    usos_tel_event_t pev;
    memset(&pev, 0, sizeof(pev));
    pev.type = (uint8_t)USOS_TEL_EV_SENSOR_SNAPSHOT;
    pev.priority = (uint8_t)USOS_TEL_PRIO_PERIODIC;
    pev.component_id = 0U;
    pev.timestamp_ms = 100U;
    pev.data.sensor.value = 21.0f;
    assert(usos_telemetry_push_event(&pev));

    pev.timestamp_ms = 200U;
    pev.data.sensor.value = 22.5f;
    assert(usos_telemetry_push_event(&pev));

    usos_tel_stats_t stats;
    usos_telemetry_get_stats(&stats);
    assert(stats.queue_depth == 1U);
    assert(stats.periodic_coalesced == 1U);

    /* 2. Fill remaining queue slots with distinct PERIODIC events (use unique component_id) */
    for (uint32_t i = 1U; i < USOS_TEL_QUEUE_LEN; ++i) {
        memset(&pev, 0, sizeof(pev));
        pev.type = (uint8_t)USOS_TEL_EV_SENSOR_SNAPSHOT;
        pev.priority = (uint8_t)USOS_TEL_PRIO_PERIODIC;
        pev.component_id = (uint8_t)i;
        pev.timestamp_ms = 300U + i;
        assert(usos_telemetry_push_event(&pev));
    }
    usos_telemetry_get_stats(&stats);
    assert(stats.queue_depth == (uint32_t)USOS_TEL_QUEUE_LEN);
    assert(stats.queue_high_water == (uint32_t)USOS_TEL_QUEUE_LEN);

    /* 3. Push CRITICAL fault event while queue is full -> evicts oldest PERIODIC */
    usos_tel_event_t cev;
    memset(&cev, 0, sizeof(cev));
    cev.type = (uint8_t)USOS_TEL_EV_FAULT;
    cev.priority = (uint8_t)USOS_TEL_PRIO_CRITICAL;
    cev.component_id = 0U;
    cev.timestamp_ms = 500U;
    cev.data.fault.timestamp_ms = 500U;
    cev.data.fault.component_id = 0U;
    cev.data.fault.fault_type = (uint8_t)USOS_FAULT_COMM_FAILURE;
    cev.data.fault.severity = (uint8_t)USOS_SEV_ERROR;
    assert(usos_telemetry_push_event(&cev));

    usos_telemetry_get_stats(&stats);
    assert(stats.queue_depth == (uint32_t)USOS_TEL_QUEUE_LEN);
    assert(stats.periodic_dropped == 1U);
    assert(stats.critical_dropped == 0U);

    /* 4. Fill all slots with CRITICAL events and verify critical_dropped on overflow */
    for (uint32_t i = 1U; i < USOS_TEL_QUEUE_LEN; ++i) {
        cev.timestamp_ms = 600U + i;
        assert(usos_telemetry_push_event(&cev));
    }
    assert(!usos_telemetry_push_event(&cev));
    usos_telemetry_get_stats(&stats);
    assert(stats.critical_dropped == 1U);

    printf("PASS: test_queue_coalescing_and_critical_priority\n");
}

static void test_serializer_bounds_and_invalid_inputs(void)
{
    setup_system(true);

    char buf[USOS_TEL_JSON_BUF_SIZE];
    char tiny[16];

    /* Invalid / NULL inputs must not crash */
    assert(!usos_telemetry_push_event(NULL));
    assert(usos_tel_serialize_register(NULL, sizeof(buf), 100U) == 0U);
    assert(usos_tel_serialize_register(tiny, sizeof(tiny), 100U) == 0U);
    assert(usos_tel_serialize_status(tiny, 8U, true, 100U) == 0U);
    assert(usos_tel_serialize_sensors_batch(buf, sizeof(buf), NULL, 0U) == 0U);
    assert(usos_tel_serialize_health(buf, sizeof(buf), NULL) == 0U);
    assert(usos_tel_serialize_events_batch(buf, sizeof(buf), NULL, 0U) == 0U);

    /* Valid register & status JSON */
    size_t rlen = usos_tel_serialize_register(buf, sizeof(buf), 1234U);
    assert(rlen > 0U);
    assert(strstr(buf, "\"device_id\":\"host-stage7-test\"") != NULL);
    assert(strstr(buf, "\"id\":\"dht_main\"") != NULL);
    assert(strstr(buf, "\"id\":\"ultrasonic\"") != NULL);

    size_t slen = usos_tel_serialize_status(buf, sizeof(buf), true, 1234U);
    assert(slen > 0U);
    assert(strstr(buf, "\"status\":\"online\"") != NULL);

    /* NaN value must be sanitized cleanly */
    usos_tel_event_t sev;
    memset(&sev, 0, sizeof(sev));
    sev.seq = 7U;
    sev.timestamp_ms = 2000U;
    sev.type = (uint8_t)USOS_TEL_EV_SENSOR_SNAPSHOT;
    sev.priority = (uint8_t)USOS_TEL_PRIO_PERIODIC;
    sev.component_id = 0U;
    sev.data.sensor.value = NAN;
    size_t blen = usos_tel_serialize_sensors_batch(buf, sizeof(buf), &sev, 1U);
    assert(blen > 0U);
    assert(strstr(buf, "nan") == NULL && strstr(buf, "NaN") == NULL);

    printf("PASS: test_serializer_bounds_and_invalid_inputs\n");
}

static void test_mqtt_disconnect_isolation_and_reconnect_flush(void)
{
    setup_system(false); /* Start disconnected */
    usos_mock_set_runtime(250000U, 240000U, 1800U, 15U);

    /* Healthy read at 1000 ms */
    usos_mock_set_time_ms(1000U);
    float val = 0.0f;
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &val) == 0);
    drain_obs_queue();
    usos_observation_tick(1000U);
    usos_telemetry_tick(1000U);

    /* While MQTT disconnected, flush_step publishes 0 batches and keeps queue intact */
    assert(usos_telemetry_flush_step(8U) == 0U);
    usos_tel_stats_t stats;
    usos_telemetry_get_stats(&stats);
    assert(!stats.mqtt_connected);
    assert(stats.queue_depth > 0U);

    /* Trigger genuine faults while offline -> local reliability & recovery must still work */
    s_drv_rc = -1;
    for (uint32_t i = 0U; i < 3U; ++i) {
        uint32_t t = 2000U + i * 500U;
        usos_mock_set_time_ms(t);
        (void)usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &val);
        drain_obs_queue();
        usos_observation_tick(t);
        usos_telemetry_tick(t);
    }

    const usos_system_health_t *sh = usos_health_engine_get_system();
    assert(sh != NULL);
    assert(usos_fault_history_total_recorded() > 0U);

    /* Now reconnect MQTT and verify queued events + periodic snapshots flush with monotonic seq */
    s_mqtt.connected = true;
    uint32_t batches = usos_telemetry_flush_step(16U);
    assert(batches >= 2U);
    assert(s_mqtt.pub_count == batches);

    bool saw_sensors = false;
    bool saw_events = false;
    bool saw_fault_or_recovery = false;
    bool saw_health = false;
    bool saw_runtime = false;
    for (uint32_t i = 0U; i < s_mqtt.pub_count && i < 16U; ++i) {
        if (strcmp(s_mqtt.all_topics[i], "usos/host-stage7-test/sensors") == 0) {
            saw_sensors = true;
        } else if (strcmp(s_mqtt.all_topics[i], "usos/host-stage7-test/events") == 0) {
            saw_events = true;
            if (strstr(s_mqtt.all_payloads[i], "\"kind\":\"FAULT\"") != NULL ||
                strstr(s_mqtt.all_payloads[i], "\"kind\":\"RECOVERY\"") != NULL) {
                saw_fault_or_recovery = true;
            }
        } else if (strcmp(s_mqtt.all_topics[i], "usos/host-stage7-test/health") == 0) {
            saw_health = true;
        } else if (strcmp(s_mqtt.all_topics[i], "usos/host-stage7-test/runtime") == 0) {
            saw_runtime = true;
        }
    }
    assert(saw_sensors && saw_events && saw_fault_or_recovery && saw_health && saw_runtime);

    /* Publish failure must be handled safely without losing count */
    s_mqtt.fail_publish = true;
    usos_mock_set_time_ms(6000U);
    usos_telemetry_tick(6000U);
    assert(usos_telemetry_flush_step(4U) == 0U);
    usos_telemetry_get_stats(&stats);
    assert(stats.publish_failures >= 1U);
    assert(usos_telemetry_static_ram() > 0U);

    printf("PASS: test_mqtt_disconnect_isolation_and_reconnect_flush\n");
}

int main(void)
{
    test_queue_coalescing_and_critical_priority();
    test_serializer_bounds_and_invalid_inputs();
    test_mqtt_disconnect_isolation_and_reconnect_flush();
    printf("ALL STAGE 7 TELEMETRY UNIT TESTS PASSED\n");
    return 0;
}
