#include "usos.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_sensor_monitor.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern void usos_mock_set_task_restart_fn(int (*fn)(uint8_t));
extern void usos_mock_set_bus_recover_rc(int rc);
extern int usos_wrap_dispatch(const char *symbol_or_id,
                              int (*real_fn)(float *out_val, void *ctx),
                              void *ctx, float *out_val);

uint32_t usos_startup_static_ram(void) { return 1U; }

/* Controllable mock driver state */
static int s_drv0_rc = 0;
static float s_drv0_val = 25.0f;
static int s_drv0_calls = 0;
static int s_reinit0_calls = 0;
static int s_reinit0_rc = -1;
static int s_hw_reset0_calls = 0;
static int s_hw_reset0_rc = -1;

static int s_drv1_rc = 0;
static float s_drv1_val = 1013.0f;
static int s_drv1_calls = 0;
static int s_reinit1_calls = 0;
static int s_reinit1_rc = 0;

static int s_task_restart_calls = 0;
static int s_task_restart_rc = -1;

static int drv0_read(float *out_val, void *ctx)
{
    (void)ctx;
    s_drv0_calls++;
    if (s_drv0_rc == 0 && out_val != NULL) {
        *out_val = s_drv0_val;
    }
    return s_drv0_rc;
}

static int drv0_reinit(void)
{
    s_reinit0_calls++;
    if (s_reinit0_rc == 0) {
        s_drv0_rc = 0;
    }
    return s_reinit0_rc;
}

static int drv0_hw_reset(void)
{
    s_hw_reset0_calls++;
    if (s_hw_reset0_rc == 0) {
        s_drv0_rc = 0;
    }
    return s_hw_reset0_rc;
}

static int drv1_read(float *out_val, void *ctx)
{
    (void)ctx;
    s_drv1_calls++;
    if (s_drv1_rc == 0 && out_val != NULL) {
        *out_val = s_drv1_val;
    }
    return s_drv1_rc;
}

static int drv1_reinit(void)
{
    s_reinit1_calls++;
    return s_reinit1_rc;
}

static int mock_task_restart(uint8_t idx)
{
    (void)idx;
    s_task_restart_calls++;
    return s_task_restart_rc;
}

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "host-stage5-test",
    .sensors = {
        USOS_SENSOR_DHT22("dht0",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .task_restart_safe = false,
            .wrapped_symbol = "DHT0_Read",
            .reinit_fn = drv0_reinit,
            .hw_reset_fn = drv0_hw_reset
        ),
        USOS_SENSOR_BMP280("bmp1",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .task_restart_safe = true,
            .wrapped_symbol = "BMP1_Read",
            .reinit_fn = drv1_reinit,
            .hw_reset_fn = NULL
        )
    }
);

static void reset_all(void)
{
    usos_mock_reset();
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();

    s_drv0_rc = 0;
    s_drv0_val = 25.0f;
    s_drv0_calls = 0;
    s_reinit0_calls = 0;
    s_reinit0_rc = -1;
    s_hw_reset0_calls = 0;
    s_hw_reset0_rc = -1;

    s_drv1_rc = 0;
    s_drv1_val = 1013.0f;
    s_drv1_calls = 0;
    s_reinit1_calls = 0;
    s_reinit1_rc = 0;

    s_task_restart_calls = 0;
    s_task_restart_rc = -1;
    usos_mock_set_task_restart_fn(mock_task_restart);
    usos_mock_set_bus_recover_rc(0);

    usos_recovery_bind_retry_fn(0U, drv0_read, NULL);
    usos_recovery_bind_retry_fn(1U, drv1_read, NULL);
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

static bool history_has_fault(usos_fault_type_t type)
{
    uint32_t n = usos_fault_history_count();
    for (uint32_t i = 0U; i < n; ++i) {
        usos_fault_event_t ev;
        if (usos_fault_history_get(i, &ev) && ev.fault_type == (uint8_t)type) {
            return true;
        }
    }
    return false;
}

/* Category A: Basic transient recovery via RETRY + verification -> HEALTHY */
static void test_cat_a_basic_retry_recovery(void)
{
    reset_all();
    s_drv0_rc = -1;

    /* Inject 3 consecutive comm failures -> FAULT -> tick triggers RETRY */
    push_obs(0U, 1000U, -1, 1000U, 0.0f);
    push_obs(0U, 1500U, -1, 1000U, 0.0f);
    push_obs(0U, 2000U, -1, 1000U, 0.0f);
    usos_reliability_tick(2000U);

    const usos_recovery_ctx_t *r = usos_recovery_get_ctx(0U);
    assert(r != NULL);
    assert(r->state == USOS_REC_STATE_COOLDOWN);
    assert(r->current_tier == USOS_REC_TIER_RETRY);
    assert(s_drv0_calls == 1);

    /* Transient fault clears before cooldown expires */
    s_drv0_rc = 0;
    s_drv0_val = 26.2f;

    /* Advance past 1000ms cooldown -> RETRY executes and succeeds -> VERIFYING */
    usos_mock_set_time_ms(3050U);
    usos_reliability_tick(3050U);
    assert(r->state == USOS_REC_STATE_VERIFYING);
    assert(s_drv0_calls == 2);

    /* Feed 2 more fresh good observations (RETRY already counted as 1/3) */
    push_obs(0U, 3600U, 0, 1000U, 26.3f);
    usos_reliability_tick(3600U);
    assert(r->state == USOS_REC_STATE_VERIFYING);
    push_obs(0U, 4100U, 0, 1000U, 26.4f);
    usos_reliability_tick(4100U);

    assert(r->state == USOS_REC_STATE_IDLE);
    assert(!r->isolated);
    const usos_component_health_t *ch = usos_health_engine_get_component(0U);
    assert(ch != NULL);
    assert(ch->state == USOS_HEALTH_HEALTHY);
}

/* Category B: Tier escalation RETRY -> REINIT_DRIVER -> RESET_HW -> ISOLATED */
static void test_cat_b_escalation_and_tier_success(void)
{
    reset_all();
    s_drv0_rc = -1;
    s_reinit0_rc = -1;
    s_hw_reset0_rc = 0; /* HW reset succeeds */

    push_obs(0U, 1000U, -1, 1000U, 0.0f);
    push_obs(0U, 1500U, -1, 1000U, 0.0f);
    push_obs(0U, 2000U, -1, 1000U, 0.0f);
    usos_reliability_tick(2000U);

    const usos_recovery_ctx_t *r = usos_recovery_get_ctx(0U);
    assert(r->current_tier == USOS_REC_TIER_RETRY);
    assert(r->retry_attempt == 2U);

    /* Retry 2 fails -> prepares attempt 3 */
    usos_mock_set_time_ms(3100U);
    usos_reliability_tick(3100U);
    assert(r->current_tier == USOS_REC_TIER_RETRY);
    assert(r->retry_attempt == 3U);

    /* Retry 3 fails -> escalates to REINIT_DRIVER */
    usos_mock_set_time_ms(4200U);
    usos_reliability_tick(4200U);
    assert(r->current_tier == USOS_REC_TIER_REINIT_DRIVER);

    /* Execute REINIT_DRIVER (fails) -> escalates to RESET_HW */
    usos_mock_set_time_ms(5300U);
    usos_reliability_tick(5300U);
    assert(s_reinit0_calls == 1);
    assert(r->current_tier == USOS_REC_TIER_RESET_HW);
    assert(r->state == USOS_REC_STATE_COOLDOWN);

    /* Execute RESET_HW (succeeds) -> VERIFYING */
    usos_mock_set_time_ms(6400U);
    usos_reliability_tick(6400U);
    assert(r->current_tier == USOS_REC_TIER_RESET_HW);
    assert(s_hw_reset0_calls == 1);
    assert(r->state == USOS_REC_STATE_VERIFYING);

    /* 3 fresh good observations -> IDLE (HEALTHY) */
    push_obs(0U, 7000U, 0, 1000U, 24.0f);
    usos_reliability_tick(7000U);
    push_obs(0U, 7500U, 0, 1000U, 24.1f);
    usos_reliability_tick(7500U);
    push_obs(0U, 8000U, 0, 1000U, 24.2f);
    usos_reliability_tick(8000U);
    assert(r->state == USOS_REC_STATE_IDLE);
}

/* Category C: Cooldown timing, sliding-window budget, and uint32 wraparound */
static void test_cat_c_budget_cooldown_and_wraparound(void)
{
    reset_all();
    usos_recovery_policy_t pol = usos_recovery_default_policy();
    pol.max_retries = 2U;
    pol.cooldown_ms = 1000U;
    pol.window_ms = 5000U;
    pol.max_recoveries_per_window = 3U;
    usos_recovery_set_policy(0U, &pol);

    /* Test budget pruning across uint32_t wraparound */
    usos_recovery_budget_t b = {0};
    assert(usos_recovery_budget_consume(&b, &pol, 0xFFFFFF00U));
    assert(usos_recovery_budget_consume(&b, &pol, 0xFFFFFF80U));
    assert(usos_recovery_budget_consume(&b, &pol, 0x00000010U));
    assert(usos_recovery_budget_remaining(&b, &pol, 0x00000020U) == 0U);
    assert(!usos_recovery_budget_consume(&b, &pol, 0x00000020U));

    /* Advance past 5000ms from 0xFFFFFF00U -> old entries expire */
    uint32_t after_window = 0xFFFFFF00U + 5001U;
    assert(usos_recovery_budget_remaining(&b, &pol, after_window) >= 1U);

    /* Now test cooldown enforcement + budget exhaustion -> ISOLATED */
    s_drv0_rc = -1;
    push_obs(0U, 1000U, -1, 1000U, 0.0f);
    push_obs(0U, 1500U, -1, 1000U, 0.0f);
    push_obs(0U, 2000U, -1, 1000U, 0.0f);
    usos_reliability_tick(2000U);

    const usos_recovery_ctx_t *r = usos_recovery_get_ctx(0U);
    assert(r->total_attempts == 1U);

    /* Tick before cooldown expires (2500ms < 2000 + 1000) -> no new attempt */
    usos_mock_set_time_ms(2500U);
    usos_reliability_tick(2500U);
    assert(r->total_attempts == 1U);
    assert(r->state == USOS_REC_STATE_COOLDOWN);

    /* Tick at 3000ms -> attempt 2 */
    usos_mock_set_time_ms(3000U);
    usos_reliability_tick(3000U);
    assert(r->total_attempts == 2U);

    /* Tick at 4000ms -> attempt 3 (REINIT_DRIVER fails) */
    usos_mock_set_time_ms(4000U);
    usos_reliability_tick(4000U);
    assert(r->total_attempts == 3U);

    /* Tick at 5000ms -> budget (3/5000ms) exhausted -> ISOLATED */
    usos_mock_set_time_ms(5000U);
    usos_reliability_tick(5000U);
    assert(r->state == USOS_REC_STATE_ISOLATED);
    assert(usos_recovery_is_isolated(0U));
}

/* Category D: Post-recovery verification rejects stale obs & handles timeout */
static void test_cat_d_verification_stale_and_timeout(void)
{
    reset_all();
    usos_recovery_verify_t v;
    usos_recovery_policy_t p = usos_recovery_default_policy();
    p.verify_required_obs = 3U;
    p.verify_timeout_ms = 2000U;

    /* Seed last sample at t=1000ms */
    push_obs(0U, 1000U, 0, 1000U, 25.0f);
    usos_recovery_verify_begin(&v, 0U, 1000U);

    /* Repeatedly stepping with no new sample (timestamp still 1000ms) -> 0 progress */
    assert(usos_recovery_verify_step(&v, 0U, &p, 1500U) == 0);
    assert(v.good_obs_count == 0U);

    /* Out-of-range sample -> immediate verification failure (-1) */
    push_obs(0U, 1600U, 0, 1000U, 999.0f);
    assert(usos_recovery_verify_step(&v, 0U, &p, 1600U) == -1);

    /* Timeout test */
    push_obs(0U, 2000U, 0, 1000U, 25.0f);
    usos_recovery_verify_begin(&v, 0U, 2000U);
    assert(usos_recovery_verify_step(&v, 0U, &p, 3500U) == 0);
    assert(usos_recovery_verify_step(&v, 0U, &p, 4001U) == -1);
}

/* Category E: TASK_RESTART opt-in safety */
static void test_cat_e_task_restart_opt_in(void)
{
    reset_all();

    /* Sensor 0 has task_restart_safe = false -> must skip TASK_RESTART -> ISOLATED */
    usos_recovery_policy_t pol0 = usos_recovery_default_policy();
    pol0.max_retries = 1U;
    pol0.cooldown_ms = 100U;
    pol0.max_tier = USOS_REC_TIER_TASK_RESTART;
    pol0.task_restart_safe = true; /* Policy true, but sensor config is false! */
    usos_recovery_set_policy(0U, &pol0);

    s_drv0_rc = -1;
    push_obs(0U, 1000U, -1, 1000U, 0.0f);
    push_obs(0U, 1100U, -1, 1000U, 0.0f);
    push_obs(0U, 1200U, -1, 1000U, 0.0f);
    usos_reliability_tick(1200U); /* RETRY */
    usos_mock_set_time_ms(1300U); usos_reliability_tick(1300U); /* REINIT */
    usos_mock_set_time_ms(1400U); usos_reliability_tick(1400U); /* RESET_HW */
    usos_mock_set_time_ms(1500U); usos_reliability_tick(1500U); /* Must skip TASK_RESTART */

    assert(s_task_restart_calls == 0);
    assert(usos_recovery_is_isolated(0U));

    /* Sensor 1 has task_restart_safe = true -> executes TASK_RESTART when enabled */
    usos_recovery_policy_t pol1 = usos_recovery_default_policy();
    pol1.max_retries = 1U;
    pol1.cooldown_ms = 100U;
    pol1.max_tier = USOS_REC_TIER_TASK_RESTART;
    pol1.task_restart_safe = true;
    pol1.max_recoveries_per_window = 10U;
    usos_recovery_set_policy(1U, &pol1);

    s_drv1_rc = -1;
    s_reinit1_rc = -1;
    usos_mock_set_bus_recover_rc(-1);
    s_task_restart_rc = 0;

    push_obs(1U, 2000U, -1, 1000U, 0.0f);
    push_obs(1U, 2100U, -1, 1000U, 0.0f);
    push_obs(1U, 2200U, -1, 1000U, 0.0f);
    usos_reliability_tick(2200U); /* RETRY */
    usos_mock_set_time_ms(2300U); usos_reliability_tick(2300U); /* REINIT */
    usos_mock_set_time_ms(2400U); usos_reliability_tick(2400U); /* RESET_HW */
    usos_mock_set_time_ms(2500U); usos_reliability_tick(2500U); /* TASK_RESTART */

    assert(s_task_restart_calls == 1);
    assert(usos_recovery_get_ctx(1U)->current_tier == USOS_REC_TIER_TASK_RESTART);
    assert(usos_recovery_get_ctx(1U)->state == USOS_REC_STATE_VERIFYING);
}

/* Category F: Isolation stops hammering dead sensor while healthy sensor continues */
static void test_cat_f_isolation_and_multi_sensor_independence(void)
{
    reset_all();
    usos_recovery_policy_t pol = usos_recovery_default_policy();
    pol.max_retries = 1U;
    pol.cooldown_ms = 100U;
    usos_recovery_set_policy(0U, &pol);

    s_drv0_rc = -1;
    push_obs(0U, 1000U, -1, 1000U, 0.0f);
    push_obs(0U, 1100U, -1, 1000U, 0.0f);
    push_obs(0U, 1200U, -1, 1000U, 0.0f);
    usos_reliability_tick(1200U);
    usos_mock_set_time_ms(1300U); usos_reliability_tick(1300U);
    usos_mock_set_time_ms(1400U); usos_reliability_tick(1400U);
    usos_mock_set_time_ms(1500U); usos_reliability_tick(1500U);

    assert(usos_recovery_is_isolated(0U));
    assert(history_has_fault(USOS_FAULT_COMPONENT_ISOLATED));

    /* Wrapper must short-circuit isolated sensor without calling driver */
    int calls_before = s_drv0_calls;
    float dummy = 0.0f;
    assert(usos_wrap_dispatch("DHT0_Read", drv0_read, NULL, &dummy) == -1);
    assert(s_drv0_calls == calls_before);

    /* Sensor 1 continues normal operation and stays HEALTHY */
    float p_val = 0.0f;
    usos_mock_set_time_ms(1600U);
    assert(usos_wrap_dispatch("BMP1_Read", drv1_read, NULL, &p_val) == 0);
    usos_observation_tick(1600U);
    assert(fabsf(p_val - 1013.0f) < 0.01f);
    assert(!usos_recovery_is_isolated(1U));
    assert(usos_health_engine_get_component(1U)->state == USOS_HEALTH_HEALTHY);
    assert(usos_recovery_static_ram() > 0U);
}

int main(void)
{
    test_cat_a_basic_retry_recovery();
    test_cat_b_escalation_and_tier_success();
    test_cat_c_budget_cooldown_and_wraparound();
    test_cat_d_verification_stale_and_timeout();
    test_cat_e_task_restart_opt_in();
    test_cat_f_isolation_and_multi_sensor_independence();
    printf("ALL STAGE 5 UNIT TESTS PASSED\n");
    return 0;
}
