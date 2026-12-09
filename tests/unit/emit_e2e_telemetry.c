#include "usos.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_telemetry.h"
#include "../../src/telemetry/usos_telemetry_internal.h"
#include <assert.h>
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

static int s_dht_rc = 0;
static float s_dht_val = 24.5f;
static int s_bmp_rc = -1;

static int read_dht(float *out_val, void *ctx)
{
    (void)ctx;
    if (s_dht_rc == 0 && out_val != NULL) {
        *out_val = s_dht_val;
    }
    return s_dht_rc;
}

static int read_bmp(float *out_val, void *ctx)
{
    (void)ctx;
    (void)out_val;
    return s_bmp_rc;
}

static int reinit_fail(void) { return -1; }

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-e2e-01",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main",
            .address_or_pin = 4U,
            .min_rate_ms = 2000U,
            .max_rate_ms = 10000U,
            .adaptive_allowed = true,
            .wrapped_symbol = "DHT_Read"),
        USOS_SENSOR_BMP280("bmp_env",
            .bus_port = 0U,
            .address_or_pin = 0x76U,
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .reinit_fn = reinit_fail,
            .wrapped_symbol = "BMP280_ReadPressure")
    }
);

static bool s_connected = true;

static bool e2e_is_connected(void *ctx)
{
    (void)ctx;
    return s_connected;
}

static int e2e_publish(const char *topic, const char *payload, size_t len,
                       int qos, bool retain, void *ctx)
{
    (void)qos;
    (void)retain;
    (void)ctx;
    printf("%s\t%.*s\n", topic, (int)len, payload);
    return 0;
}

static void drain_obs(void)
{
    usos_obs_event_t ev;
    while (usos_pal_obs_queue_recv(&ev, 0U)) {
        usos_observation_process_event(&ev);
    }
}

int main(void)
{
    usos_mock_reset();
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_adaptive_init(NULL);

    usos_tel_transport_t tr = {
        .is_connected = e2e_is_connected,
        .publish = e2e_publish,
        .ctx = NULL
    };
    usos_telemetry_init(&tr);

    char buf[USOS_TEL_JSON_BUF_SIZE];
    size_t slen = usos_tel_serialize_status(buf, sizeof(buf), true, 100U);
    printf("usos/esp32-e2e-01/status\t%.*s\n", (int)slen, buf);
    size_t rlen = usos_tel_serialize_register(buf, sizeof(buf), 100U);
    printf("usos/esp32-e2e-01/register\t%.*s\n", (int)rlen, buf);

    /* Phase 1: Normal operation while connected */
    usos_mock_set_runtime(280000U, 275000U, 1800U, 14U);
    usos_mock_set_time_ms(1000U);
    float v = 0.0f;
    (void)usos_wrap_dispatch("DHT_Read", read_dht, NULL, &v);
    drain_obs();
    usos_observation_tick(1000U);
    usos_telemetry_tick(1000U);
    (void)usos_telemetry_flush_step(16U);

    /* Phase 2: Disconnect network, trigger BMP280 faults & recovery locally */
    s_connected = false;
    for (uint32_t i = 0U; i < 4U; ++i) {
        uint32_t t = 2500U + i * 500U;
        usos_mock_set_time_ms(t);
        (void)usos_wrap_dispatch("BMP280_ReadPressure", read_bmp, NULL, &v);
        drain_obs();
        usos_observation_tick(t);
        usos_telemetry_tick(t);
        assert(usos_telemetry_flush_step(8U) == 0U);
    }
    assert(usos_fault_history_total_recorded() > 0U);

    /* Phase 3: Reconnect and flush preserved critical + periodic telemetry */
    s_connected = true;
    (void)usos_telemetry_flush_step(32U);
    return 0;
}
