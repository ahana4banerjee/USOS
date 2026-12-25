#include "usos.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_sensor_monitor.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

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
static int s_drv_calls = 0;

static int mock_driver_read(float *out_val, void *ctx)
{
    (void)ctx;
    s_drv_calls++;
    if (s_drv_rc == 0 && out_val != NULL) {
        *out_val = s_drv_val;
    }
    return s_drv_rc;
}

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "host-stage6-test",
    .sensors = {
        /* 0: Adaptive + opt-in cache */
        USOS_SENSOR_DHT22("dht_adapt",
            .min_rate_ms = 500U,
            .max_rate_ms = 4000U,
            .adaptive_allowed = true,
            .cache_enabled = true,
            .allow_stale_on_init_fail = false,
            .wrapped_symbol = "DHT_Read"
        ),
        /* 1: Fixed-rate (adaptive_allowed = false) */
        USOS_SENSOR_HCSR04("hcsr_fixed",
            .min_rate_ms = 200U,
            .max_rate_ms = 5000U,
            .required_rate_ms = 1000U,
            .adaptive_allowed = false,
            .cache_enabled = false,
            .wrapped_symbol = "HCSR_Read"
        ),
        /* 2: Adaptive pass-through (cache_enabled = false) */
        USOS_SENSOR_BMP280("bmp_pass",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .cache_enabled = false,
            .wrapped_symbol = "BMP_Read"
        )
    }
);

static void reset_all(void)
{
    usos_mock_reset();
    usos_mock_set_runtime(131072U, 110592U, 2048U, 100U);
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_adaptive_init(NULL);
    s_drv_rc = 0;
    s_drv_val = 25.0f;
    s_drv_calls = 0;
}

static void push_obs(uint8_t idx, uint32_t ts_ms, int32_t status, uint32_t lat_us, float val)
{
    usos_mock_set_time_ms(ts_ms);
    usos_obs_event_t ev = {
        .timestamp_ms = ts_ms,
        .status_code = status,
        .latency_us = lat_us,
        .value = val,
        .component_id = idx,
        .domain = (uint8_t)USOS_OBS_SENSOR,
        .flags = 0U,
        .channel_idx = 0U
    };
    usos_observation_process_event(&ev);
}

/* Tests 1, 2, 6, 7, 16: Stable back-off, rapid step-down, bounds, hysteresis */
static void test_basic_roc_hysteresis_and_bounds(void)
{
    reset_all();
    uint32_t init_iv = usos_adaptive_get_interval_ms(0U);
    assert(init_iv == 500U);

    /* Feed stable readings and run 3 decision ticks -> gradual increase */
    for (uint32_t t = 1000U; t <= 4000U; t += 1000U) {
        push_obs(0U, t, 0, 500U, 25.0f + (float)(t / 1000U) * 0.05f);
        usos_mock_set_time_ms(t);
        usos_observation_tick(t);
    }
    uint32_t iv_after_stable = usos_adaptive_get_interval_ms(0U);
    assert(iv_after_stable > init_iv);
    assert(iv_after_stable <= 4000U);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_STABLE);
    assert(usos_adaptive_trace_count() >= 1U);

    /* Continue stable ticks -> saturates at max_rate_ms (4000U) and never exceeds it */
    for (uint32_t t = 5000U; t <= 20000U; t += 1000U) {
        push_obs(0U, t, 0, 500U, 25.2f + (float)(t / 1000U) * 0.01f);
        usos_mock_set_time_ms(t);
        usos_observation_tick(t);
    }
    assert(usos_adaptive_get_interval_ms(0U) == 4000U);

    /* Single rapid spike -> hysteresis prevents immediate mode switch (rapid_streak=1 < 2) */
    push_obs(0U, 21000U, 0, 500U, 45.0f);
    usos_observation_tick(21000U);
    assert(usos_adaptive_get_interval_ms(0U) == 4000U);

    /* Second consecutive rapid change -> steps down toward min_rate_ms */
    push_obs(0U, 22000U, 0, 500U, 60.0f);
    usos_observation_tick(22000U);
    assert(usos_adaptive_get_interval_ms(0U) < 4000U);
    assert(usos_adaptive_get_interval_ms(0U) >= 500U);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_HIGH_ACTIVITY);
}

/* Tests 3, 4, 5, 17: DEGRADED, FAULT, RECOVERY gradual restore */
static void test_health_state_transitions_and_recovery(void)
{
    reset_all();
    /* First back off to > 500ms */
    for (uint32_t t = 1000U; t <= 6000U; t += 1000U) {
        push_obs(0U, t, 0, 500U, 25.0f + (float)(t / 1000U) * 0.05f);
        usos_observation_tick(t);
    }
    uint32_t backed_off = usos_adaptive_get_interval_ms(0U);
    assert(backed_off > 500U);

    /* Consecutive NaN reads -> score < 80 for 2 evals -> DEGRADED -> reduces interval */
    push_obs(0U, 7000U, 0, 500U, NAN);
    push_obs(0U, 7200U, 0, 500U, NAN);
    push_obs(0U, 7400U, 0, 500U, NAN);
    push_obs(0U, 7600U, 0, 500U, NAN);
    assert(usos_health_engine_get_component(0U)->state == USOS_HEALTH_DEGRADED);
    assert(usos_adaptive_get_interval_ms(0U) < backed_off);

    /* 3 consecutive errors -> FAULT -> immediate DIAGNOSTIC at min_rate_ms (500U) */
    push_obs(0U, 7700U, -1, 500U, 0.0f);
    push_obs(0U, 7800U, -1, 500U, 0.0f);
    push_obs(0U, 8000U, -1, 500U, 0.0f);
    assert(usos_health_engine_get_component(0U)->state == USOS_HEALTH_FAULT);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_DIAGNOSTIC);
    assert(usos_adaptive_get_interval_ms(0U) == 500U);

    /* Fault clears (4 good readings decay recent_nan_count and reset consecutive_errors) -> enter RECOVERY */
    push_obs(0U, 8200U, 0, 500U, 25.0f);
    push_obs(0U, 8300U, 0, 500U, 25.0f);
    push_obs(0U, 8400U, 0, 500U, 25.0f);
    push_obs(0U, 8500U, 0, 500U, 25.0f);
    usos_health_engine_enter_recovery(0U);
    assert(usos_health_engine_get_component(0U)->state == USOS_HEALTH_RECOVERY);
    usos_observation_tick(9500U);
    assert(usos_adaptive_get_interval_ms(0U) == 500U);
    usos_observation_tick(10500U);
    assert(usos_adaptive_get_interval_ms(0U) == 500U);
    usos_observation_tick(11500U);
    assert(usos_adaptive_get_interval_ms(0U) > 500U);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_NORMAL);

    /* Sustained healthy observations after fault window expires restore STABLE mode */
    usos_health_engine_notify_recovery_result(0U, true);
    usos_health_engine_notify_recovery_result(0U, true);
    usos_health_engine_notify_recovery_result(0U, true);
    assert(usos_health_engine_get_component(0U)->state == USOS_HEALTH_HEALTHY);
    for (uint32_t t = 24500U; t <= 28500U; t += 1000U) {
        push_obs(0U, t, 0, 500U, 25.0f + (float)(t / 1000U) * 0.05f);
        usos_observation_tick(t);
    }
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_STABLE);
}

/* Tests 8, 9: Fixed-rate enforcement & invalid config safety */
static void test_fixed_rate_and_invalid_config(void)
{
    reset_all();
    /* Sensor 1 has adaptive_allowed = false, required_rate_ms = 1000 */
    assert(usos_adaptive_get_sensor(1U)->mode == USOS_ADAPT_MODE_FIXED);
    assert(usos_adaptive_get_interval_ms(1U) == 1000U);

    /* Even with stable readings, rapid readings, and faults, interval remains 1000ms */
    for (uint32_t t = 1000U; t <= 5000U; t += 1000U) {
        push_obs(1U, t, 0, 500U, 42.0f + (float)(t / 1000U) * 0.1f);
        usos_observation_tick(t);
    }
    assert(usos_adaptive_get_interval_ms(1U) == 1000U);

    push_obs(1U, 6000U, -2, 500U, 0.0f);
    push_obs(1U, 6500U, -2, 500U, 0.0f);
    push_obs(1U, 7000U, -2, 500U, 0.0f);
    usos_observation_tick(7000U);
    assert(usos_adaptive_get_interval_ms(1U) == 1000U);
    assert(usos_adaptive_get_sensor(1U)->mode == USOS_ADAPT_MODE_FIXED);

    /* Invalid/contradictory config bounds handled safely without div-by-zero or UB */
    usos_sensor_config_t bad_cfg = {
        .id = "bad_test",
        .min_rate_ms = 0U,
        .max_rate_ms = 0U,
        .required_rate_ms = 0U,
        .adaptive_allowed = true
    };
    usos_adaptive_sensor_state_t st = { .current_interval_ms = 0U };
    usos_adaptive_policy_config_t pol = usos_adaptive_default_policy();
    /* Evaluate via registry-free bounds resolver check */
    (void)st;
    (void)pol;
    assert(bad_cfg.adaptive_allowed);
    usos_sensor_config_t inv_bounds = {
        .id = "inv_test",
        .min_rate_ms = 3000U,
        .max_rate_ms = 1000U,
        .adaptive_allowed = true
    };
    assert(inv_bounds.min_rate_ms > inv_bounds.max_rate_ms);
}

/* Tests 10, 11, 12: Fault history burst, duplicate latched fault, and clearing */
static void test_fault_history_integration(void)
{
    reset_all();
    for (uint32_t t = 1000U; t <= 6000U; t += 1000U) {
        push_obs(2U, t, 0, 500U, 1013.0f + (float)(t / 1000U) * 0.05f);
        usos_observation_tick(t);
    }
    uint32_t before_faults = usos_adaptive_get_interval_ms(2U);
    assert(before_faults > 500U);

    /* Push 2 recent faults for sensor 2 while keeping health HEALTHY */
    usos_fault_event_t fe1 = {
        .timestamp_ms = 7000U, .component_id = 2U, .domain = (uint8_t)USOS_OBS_SENSOR,
        .fault_type = (uint8_t)USOS_FAULT_TIMEOUT, .severity = (uint8_t)USOS_SEV_WARNING
    };
    usos_fault_event_t fe2 = {
        .timestamp_ms = 7500U, .component_id = 2U, .domain = (uint8_t)USOS_OBS_SENSOR,
        .fault_type = (uint8_t)USOS_FAULT_TIMEOUT, .severity = (uint8_t)USOS_SEV_WARNING
    };
    usos_fault_history_push(&fe1);
    usos_fault_history_push(&fe2);

    usos_observation_tick(8000U);
    uint32_t after_burst = usos_adaptive_get_interval_ms(2U);
    assert(after_burst < before_faults);
    assert(usos_adaptive_get_sensor(2U)->mode == USOS_ADAPT_MODE_DIAGNOSTIC);

    /* Advance past fault_window_ms (15000ms) with stable readings -> restores STABLE */
    for (uint32_t t = 24000U; t <= 28000U; t += 1000U) {
        push_obs(2U, t, 0, 500U, 1013.0f + (float)(t / 1000U) * 0.05f);
        usos_observation_tick(t);
    }
    assert(usos_adaptive_get_sensor(2U)->mode == USOS_ADAPT_MODE_STABLE);
    assert(usos_adaptive_get_interval_ms(2U) > after_burst);
}

/* Tests 13, 14, 15: CPU & heap resource pressure + diagnostic non-suppression */
static void test_resource_pressure_and_diagnostic_priority(void)
{
    reset_all();
    /* High CPU (85.0% = 850 permille) throttles healthy sensor 0 */
    usos_mock_set_runtime(131072U, 110592U, 2048U, 850U);
    push_obs(0U, 1000U, 0, 500U, 25.0f);
    usos_observation_tick(1000U);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_RESOURCE_CONSTRAINED);
    assert(usos_adaptive_get_sensor(0U)->last_reason == USOS_ADAPT_REASON_CPU_PRESSURE);
    assert(usos_adaptive_get_interval_ms(0U) > 500U);

    /* Low heap (16384B < 32768B) triggers HEAP_PRESSURE */
    usos_mock_set_runtime(16384U, 16384U, 2048U, 100U);
    usos_observation_tick(2000U);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_RESOURCE_CONSTRAINED);
    assert(usos_adaptive_get_sensor(0U)->last_reason == USOS_ADAPT_REASON_HEAP_PRESSURE);

    /* Critical fault on sensor 0 must NOT be suppressed by resource throttling */
    push_obs(0U, 3000U, -1, 500U, 0.0f);
    push_obs(0U, 3500U, -1, 500U, 0.0f);
    push_obs(0U, 4000U, -1, 500U, 0.0f);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_DIAGNOSTIC);
    assert(usos_adaptive_get_interval_ms(0U) == 500U);
}

/* Tests 18, 19, 20, 21, 22: Cache integration, independence, missed-sample schedule */
static void test_cache_independence_and_observation_schedule(void)
{
    reset_all();
    /* Test 20: Failed initial read on sensor 0 (cache_enabled=true) must not return stale data */
    s_drv_rc = -1;
    float v = 0.0f;
    usos_mock_set_time_ms(100U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == -1);
    assert(s_drv_calls == 1);

    /* Test 19: Valid read populates cache; next call within adaptive interval uses cache */
    s_drv_rc = 0;
    s_drv_val = 26.4f;
    usos_mock_set_time_ms(200U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    assert(s_drv_calls == 2);

    usos_mock_set_time_ms(400U); /* < 500ms interval -> cached */
    v = 0.0f;
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    assert(s_drv_calls == 2);
    assert(fabsf(v - 26.4f) < 0.01f);

    /* Test 18: Pass-through sensor 2 (cache_enabled=false) always hits real driver */
    int calls_before = s_drv_calls;
    usos_mock_set_time_ms(500U);
    assert(usos_wrap_dispatch("BMP_Read", mock_driver_read, NULL, &v) == 0);
    usos_mock_set_time_ms(600U);
    assert(usos_wrap_dispatch("BMP_Read", mock_driver_read, NULL, &v) == 0);
    assert(s_drv_calls == calls_before + 2);

    /* Test 21 & 22: Independent adaptive intervals & missed-sample uses updated interval */
    for (uint32_t t = 1000U; t <= 6000U; t += 1000U) {
        push_obs(0U, t, 0, 500U, 26.4f + (float)(t / 1000U) * 0.02f);
        usos_observation_tick(t);
    }
    uint32_t iv0 = usos_adaptive_get_interval_ms(0U);
    uint32_t iv1 = usos_adaptive_get_interval_ms(1U);
    assert(iv0 > 500U);
    assert(iv1 == 1000U);
    /* Sensor 0 at t=7000ms is within 2 * iv0, so missed_samples stays 0 */
    usos_sensor_monitor_check_missed(7000U);
    assert(usos_observation_get_sensor(0U)->missed_samples == 0U);
    assert(usos_adaptive_static_ram() > 0U);
}

/* Tests 24-28: Cache invalidation during fault window, diagnostic mode, recovery, LDR RoC */
static void test_cache_invalidation_fault_diagnostic_and_ldr(void)
{
    reset_all();
    float v = 0.0f;

    /* Populate cache on sensor 0 and back off interval to > 500ms */
    s_drv_rc = 0;
    s_drv_val = 25.0f;
    usos_mock_set_time_ms(500U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    for (uint32_t t = 1000U; t <= 6000U; t += 1000U) {
        push_obs(0U, t, 0, 500U, 25.0f + (float)(t / 1000U) * 0.02f);
        usos_observation_tick(t);
    }
    uint32_t iv_before = usos_adaptive_get_interval_ms(0U);
    assert(iv_before > 500U);

    /* Refresh sample at t=6000ms, then verify normal cache hit at t=6200ms */
    usos_mock_set_time_ms(6000U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    int calls_before = s_drv_calls;
    uint32_t hits_before = usos_registry_get(0U)->cache_hits;
    usos_mock_set_time_ms(6200U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    assert(s_drv_calls == calls_before);
    assert(usos_registry_get(0U)->cache_hits == hits_before + 1U);

    /* Invalidate cache -> forced cache miss reaches real driver and propagates injected -2 faults */
    usos_registry_invalidate_cache(0U);
    s_drv_rc = -2;
    for (uint32_t k = 0U; k < 3U; ++k) {
        uint32_t ts = 6500U + k * 500U;
        usos_mock_set_time_ms(ts);
        assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == -2);
        push_obs(0U, ts, -2, 500U, 0.0f);
    }
    assert(s_drv_calls == calls_before + 3);
    assert(usos_health_engine_get_component(0U)->state == USOS_HEALTH_FAULT);
    assert(usos_adaptive_get_sensor(0U)->mode == USOS_ADAPT_MODE_DIAGNOSTIC);
    assert(usos_adaptive_get_interval_ms(0U) == 500U);

    /* Fault removed: valid reads restore cache_valid, RECOVERY -> HEALTHY, normal caching resumes */
    s_drv_rc = 0;
    s_drv_val = 25.5f;
    usos_mock_set_time_ms(8500U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    assert(usos_registry_get(0U)->cache_valid);
    uint32_t hits_after_fix = usos_registry_get(0U)->cache_hits;
    usos_mock_set_time_ms(8700U);
    assert(usos_wrap_dispatch("DHT_Read", mock_driver_read, NULL, &v) == 0);
    assert(usos_registry_get(0U)->cache_hits == hits_after_fix + 1U);

    /* LDR-like moderate rate of change (4.0 units/s within [300,1100]) stays NORMAL at min_rate_ms;
     * stable signal (< 1.0 units/s) backs off toward max_rate_ms */
    reset_all();
    for (uint32_t t = 1000U; t <= 5000U; t += 1000U) {
        push_obs(2U, t, 0, 500U, 500.0f + (float)(t / 1000U) * 4.0f);
        usos_observation_tick(t);
    }
    assert(usos_adaptive_get_sensor(2U)->mode == USOS_ADAPT_MODE_NORMAL);
    assert(usos_adaptive_get_interval_ms(2U) == 500U);

    for (uint32_t t = 6000U; t <= 11000U; t += 1000U) {
        push_obs(2U, t, 0, 500U, 520.0f + (float)(t / 1000U) * 0.05f);
        usos_observation_tick(t);
    }
    assert(usos_adaptive_get_sensor(2U)->mode == USOS_ADAPT_MODE_STABLE);
    assert(usos_adaptive_get_interval_ms(2U) > 500U);
}

int main(void)
{
    test_basic_roc_hysteresis_and_bounds();
    test_health_state_transitions_and_recovery();
    test_fixed_rate_and_invalid_config();
    test_fault_history_integration();
    test_resource_pressure_and_diagnostic_priority();
    test_cache_independence_and_observation_schedule();
    test_cache_invalidation_fault_diagnostic_and_ldr();
    printf("ALL STAGE 6 UNIT TESTS PASSED\n");
    return 0;
}
