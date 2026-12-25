#include "usos.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_sensor_monitor.h"
#include "usos_hw_monitor.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern uint32_t usos_startup_static_ram(void);
uint32_t usos_startup_static_ram(void) { return 1U; }

typedef struct {
    int init_calls;
    int read_calls;
    int next_rc;
    float base_val;
    bool inject_nan_ch1;
} mock_ctx_t;

static int mock_init_fn(void *ctx)
{
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    if (m != NULL) {
        m->init_calls++;
    }
    return 0;
}

static int mock_dht_read_fn(void *ctx, usos_sensor_sample_t *out_sample)
{
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    m->read_calls++;
    out_sample->status_code = m->next_rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0].type = USOS_VAL_FLOAT;
    out_sample->channels[0].val.f = m->base_val;
    out_sample->channels[0].valid = (m->next_rc == 0);
    out_sample->channels[0].unit = "C";

    out_sample->channels[1].type = USOS_VAL_FLOAT;
    out_sample->channels[1].val.f = m->inject_nan_ch1 ? 150.0f : (m->base_val + 25.0f);
    out_sample->channels[1].valid = (m->next_rc == 0);
    out_sample->channels[1].unit = "%";
    return m->next_rc;
}

static int mock_mpu6050_read_fn(void *ctx, usos_sensor_sample_t *out_sample)
{
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    m->read_calls++;
    out_sample->status_code = m->next_rc;
    out_sample->channel_count = 7U;
    const char *units[7] = {"g", "g", "g", "dps", "dps", "dps", "C"};
    float vals[7] = {0.02f, -0.01f, 1.00f, 0.5f, -0.3f, 0.1f, 27.4f};
    for (uint8_t ch = 0U; ch < 7U; ++ch) {
        out_sample->channels[ch].type = USOS_VAL_FLOAT;
        out_sample->channels[ch].val.f = vals[ch];
        out_sample->channels[ch].valid = (m->next_rc == 0);
        out_sample->channels[ch].unit = units[ch];
    }
    return m->next_rc;
}

static void drain_obs_queue(void)
{
    usos_obs_event_t ev;
    while (usos_pal_obs_queue_recv(&ev, 0U)) {
        usos_observation_process_event(&ev);
    }
}

static void setup_pipeline(const usos_adapter_config_t *cfg)
{
    usos_mock_reset();
    usos_mock_set_time_ms(100U);
    assert(usos_registry_init(cfg) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_recovery_init();
    usos_adaptive_init(NULL);
}

static void test_1_classification_and_1wire_strings(void)
{
    assert(strcmp(usos_registry_category_str(USOS_CAT_ENVIRONMENTAL), "ENVIRONMENTAL") == 0);
    assert(strcmp(usos_registry_category_str(USOS_CAT_MOTION_INERTIAL), "MOTION_INERTIAL") == 0);
    assert(strcmp(usos_registry_category_str(USOS_CAT_DISTANCE_PROXIMITY), "DISTANCE_PROXIMITY") == 0);
    assert(strcmp(usos_registry_category_str(USOS_CAT_LIGHT_OPTICAL), "LIGHT_OPTICAL") == 0);
    assert(strcmp(usos_registry_bus_str(USOS_BUS_1WIRE), "1WIRE") == 0);
}

static void test_2_multichannel_dht22_and_channel_validation(void)
{
    mock_ctx_t dht_ctx = {.base_val = 25.5f, .next_rc = 0, .inject_nan_ch1 = false};
    usos_adapter_config_t cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage9-mc-dht",
        .sensors = {
            USOS_SENSOR_DHT22("dht_mc",
                .address_or_pin = 4U,
                .min_rate_ms = 2000U,
                .max_rate_ms = 10000U,
                .adaptive_allowed = true,
                .driver_ctx = &dht_ctx,
                .init_fn = mock_init_fn,
                .read_fn = mock_dht_read_fn)
        }
    };
    setup_pipeline(&cfg);
    assert(usos_registry_init_sensors() == 0);
    assert(dht_ctx.init_calls == 1);

    usos_sensor_sample_t sample;
    assert(usos_adapter_read("dht_mc", &sample) == 0);
    assert(sample.channel_count == 2U);
    assert(fabsf(sample.channels[0].val.f - 25.5f) < 0.01f);
    assert(fabsf(sample.channels[1].val.f - 50.5f) < 0.01f);

    drain_obs_queue();
    const usos_sensor_stats_t *st = usos_sensor_monitor_get(0U);
    assert(st != NULL);
    /* Secondary channel must NOT double-count total_reads */
    assert(st->total_reads == 1U);
    assert(st->channels[0].has_reading && st->channels[0].valid);
    assert(st->channels[1].has_reading && st->channels[1].valid);
    assert(fabsf(st->channels[1].last_value - 50.5f) < 0.01f);

    /* Inject out-of-range humidity (> 100%) on channel 1 */
    dht_ctx.inject_nan_ch1 = true;
    usos_mock_set_time_ms(2200U);
    assert(usos_adapter_read("dht_mc", &sample) == 0);
    drain_obs_queue();
    assert(st->total_reads == 2U);
    assert(st->channels[1].out_of_range_count == 1U);
}

static void test_3_multi_instance_isolation_and_dup_reject(void)
{
    mock_ctx_t ctx_a = {.base_val = 22.0f, .next_rc = 0};
    mock_ctx_t ctx_b = {.base_val = 28.0f, .next_rc = -1};

    usos_adapter_config_t cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage9-multi-inst",
        .sensors = {
            USOS_SENSOR_DHT22("dht_indoor",
                .address_or_pin = 4U,
                .min_rate_ms = 2000U,
                .max_rate_ms = 10000U,
                .driver_ctx = &ctx_a,
                .init_fn = mock_init_fn,
                .read_fn = mock_dht_read_fn),
            USOS_SENSOR_DHT22("dht_outdoor",
                .address_or_pin = 15U,
                .min_rate_ms = 2000U,
                .max_rate_ms = 10000U,
                .driver_ctx = &ctx_b,
                .init_fn = mock_init_fn,
                .read_fn = mock_dht_read_fn)
        }
    };
    setup_pipeline(&cfg);
    assert(usos_registry_count() == 2U);
    assert(usos_registry_find_by_id("dht_indoor") == 0);
    assert(usos_registry_find_by_id("dht_outdoor") == 1);

    usos_sensor_sample_t s0, s1;
    assert(usos_adapter_read("dht_indoor", &s0) == 0);
    assert(usos_adapter_read("dht_outdoor", &s1) == -1);
    drain_obs_queue();

    const usos_sensor_stats_t *st0 = usos_sensor_monitor_get(0U);
    const usos_sensor_stats_t *st1 = usos_sensor_monitor_get(1U);
    assert(st0->success_reads == 1U && st0->error_reads == 0U);
    assert(st1->success_reads == 0U && st1->error_reads == 1U);

    /* Duplicate ID rejection */
    usos_adapter_config_t dup_cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage9-dup",
        .sensors = {
            USOS_SENSOR_LDR("ldr_a", .address_or_pin = 34U, .min_rate_ms = 500U, .max_rate_ms = 2000U),
            USOS_SENSOR_LDR("ldr_a", .address_or_pin = 35U, .min_rate_ms = 500U, .max_rate_ms = 2000U)
        }
    };
    assert(usos_registry_init(&dup_cfg) == -3);
}

static void test_4_mpu6050_7_channel_mock(void)
{
    mock_ctx_t mpu_ctx = {.next_rc = 0};
    usos_adapter_config_t cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage9-mpu",
        .sensors = {
            USOS_SENSOR_MPU6050("imu_main",
                .bus_port = 0U,
                .address_or_pin = 0x68U,
                .required_rate_ms = 100U,
                .adaptive_allowed = false,
                .driver_ctx = &mpu_ctx,
                .init_fn = mock_init_fn,
                .read_fn = mock_mpu6050_read_fn)
        }
    };
    setup_pipeline(&cfg);
    assert(usos_registry_init_sensors() == 0);
    assert(mpu_ctx.init_calls == 1);

    usos_sensor_sample_t sample;
    assert(usos_adapter_read("imu_main", &sample) == 0);
    assert(sample.channel_count == 7U);
    drain_obs_queue();

    const usos_sensor_stats_t *st = usos_sensor_monitor_get(0U);
    assert(st->total_reads == 1U);
    assert(fabsf(st->channels[2].last_value - 1.00f) < 0.01f);
    assert(fabsf(st->channels[6].last_value - 27.4f) < 0.01f);
    for (uint8_t ch = 0U; ch < 7U; ++ch) {
        assert(st->channels[ch].has_reading && st->channels[ch].valid);
    }
}

static void test_5_shared_bus_port_separation(void)
{
    usos_adapter_config_t cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage9-bus-ports",
        .sensors = {
            USOS_SENSOR_BMP280("bmp0", .bus_port = 0U, .address_or_pin = 0x76U, .min_rate_ms = 500U, .max_rate_ms = 2000U),
            USOS_SENSOR_BMP280("bmp1", .bus_port = 1U, .address_or_pin = 0x77U, .min_rate_ms = 500U, .max_rate_ms = 2000U)
        }
    };
    setup_pipeline(&cfg);
    usos_hw_monitor_record_bus_tx(USOS_BUS_I2C, 0U, 0, 120U);
    usos_hw_monitor_record_bus_tx(USOS_BUS_I2C, 1U, -1, 250U);

    const usos_hw_bus_stats_t *p0 = usos_hw_monitor_get_port(USOS_BUS_I2C, 0U);
    const usos_hw_bus_stats_t *p1 = usos_hw_monitor_get_port(USOS_BUS_I2C, 1U);
    assert(p0 != NULL && p1 != NULL);
    assert(p0->tx_count == 1U && p0->error_count == 0U);
    assert(p1->tx_count == 1U && p1->error_count == 1U);
}

static void test_6_bounded_capacity_and_invalid_channel_count(void)
{
    usos_adapter_config_t full_cfg;
    memset(&full_cfg, 0, sizeof(full_cfg));
    full_cfg.board = USOS_BOARD_ESP32;
    full_cfg.device_id = "stage9-16-sensors";

    static char ids[USOS_MAX_SENSORS][16];
    for (uint8_t i = 0U; i < USOS_MAX_SENSORS; ++i) {
        snprintf(ids[i], sizeof(ids[i]), "ldr_%u", (unsigned)i);
        full_cfg.sensors[i] = (usos_sensor_config_t)USOS_SENSOR_LDR(
            ids[i], .address_or_pin = 34U, .min_rate_ms = 500U, .max_rate_ms = 2000U);
    }
    assert(usos_registry_init(&full_cfg) == 0);
    assert(usos_registry_count() == USOS_MAX_SENSORS);

    /* Invalid channel_count > USOS_MAX_CHANNELS rejected (-4) */
    usos_adapter_config_t bad_ch = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage9-bad-ch",
        .sensors = {
            {
                .id = "too_many_ch",
                .type = USOS_SENSOR_CUSTOM,
                .bus = USOS_BUS_I2C,
                .channel_count = USOS_MAX_CHANNELS + 1U,
                .required_rate_ms = 1000U
            }
        }
    };
    assert(usos_registry_init(&bad_ch) == -4);
}

int main(void)
{
    test_1_classification_and_1wire_strings();
    test_2_multichannel_dht22_and_channel_validation();
    test_3_multi_instance_isolation_and_dup_reject();
    test_4_mpu6050_7_channel_mock();
    test_5_shared_bus_port_separation();
    test_6_bounded_capacity_and_invalid_channel_count();
    printf("test_stage9: ALL PASSED\n");
    return 0;
}
