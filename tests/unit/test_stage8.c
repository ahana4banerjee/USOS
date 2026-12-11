#include "usos.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_adaptive.h"
#include "usos_sensor_monitor.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern void test8_set_driver_rc(int dht_rc, int bmp_rc);
extern int test8_get_dht_calls(void);
extern int test8_get_bmp_calls(void);

extern int Mock_DHT_Read(float *out_val);
extern int Mock_BMP_Read(float *out_val);

uint32_t usos_startup_static_ram(void) { return 1U; }

/* Zero-boilerplate USOS_ADAPTER: no __wrap_*, __real_*, or trampolines in this file! */
USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "host-stage8-test",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main",
            .address_or_pin = 4U,
            .min_rate_ms = 500U,
            .max_rate_ms = 4000U,
            .adaptive_allowed = true,
            .wrapped_symbol = "Mock_DHT_Read"),
        USOS_SENSOR_BMP280("bmp_env",
            .bus_port = 0U,
            .address_or_pin = 0x76U,
            .min_rate_ms = 500U,
            .max_rate_ms = 4000U,
            .adaptive_allowed = true,
            .wrapped_symbol = "Mock_BMP_Read")
    }
);

static void drain_obs_queue(void)
{
    usos_obs_event_t ev;
    while (usos_pal_obs_queue_recv(&ev, 0U)) {
        usos_observation_process_event(&ev);
    }
}

static void test_generated_wrappers_intercept_and_observe(void)
{
    usos_mock_reset();
    test8_set_driver_rc(0, 0);
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_adaptive_init(NULL);

    usos_mock_set_time_ms(1000U);

    float temp = 0.0f;
    float press = 0.0f;
    assert(Mock_DHT_Read(&temp) == 0);
    assert(Mock_BMP_Read(&press) == 0);
    assert(fabsf(temp - 23.5f) < 0.01f);
    assert(fabsf(press - 1012.4f) < 0.01f);
    assert(test8_get_dht_calls() == 1);
    assert(test8_get_bmp_calls() == 1);

    drain_obs_queue();
    const usos_sensor_stats_t *st0 = usos_observation_get_sensor(0U);
    const usos_sensor_stats_t *st1 = usos_observation_get_sensor(1U);
    assert(st0 != NULL && st0->success_reads == 1U);
    assert(st1 != NULL && st1->success_reads == 1U);

    /* Error propagation through generated wrapper */
    test8_set_driver_rc(-2, 0);
    usos_mock_set_time_ms(2000U);
    assert(Mock_DHT_Read(&temp) == -2);
    drain_obs_queue();
    assert(st0->error_reads == 1U);

    printf("PASS: test_generated_wrappers_intercept_and_observe\n");
}

static void test_invalid_adapter_and_null_handling(void)
{
    usos_adapter_config_t bad = {
        .board = USOS_BOARD_ESP32,
        .device_id = "bad",
        .sensors = {
            USOS_SENSOR_DHT22("bad_bounds",
                .min_rate_ms = 5000U,
                .max_rate_ms = 1000U,
                .wrapped_symbol = "Mock_DHT_Read")
        }
    };
    assert(usos_registry_init(&bad) == -2);
    assert(usos_registry_init(NULL) == -1);
    assert(Mock_DHT_Read(NULL) == -1);

    printf("PASS: test_invalid_adapter_and_null_handling\n");
}

int main(void)
{
    test_generated_wrappers_intercept_and_observe();
    test_invalid_adapter_and_null_handling();
    printf("ALL STAGE 8 WRAPPER GENERATION TESTS PASSED\n");
    return 0;
}
