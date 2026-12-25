#include "usos_recovery.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_sensor_monitor.h"
#include "usos_health_engine.h"
#include "usos_fault_history.h"
#include "usos_pal_rtos.h"
#include "usos_pal_hw.h"
#include <stddef.h>
#include <string.h>

typedef struct {
    usos_recovery_retry_fn_t fn;
    void *ctx;
} usos_retry_binding_t;

static usos_recovery_ctx_t s_ctx[USOS_MAX_SENSORS];
static usos_recovery_policy_t s_policy[USOS_MAX_SENSORS];
static usos_retry_binding_t s_retry_bindings[USOS_MAX_SENSORS];
static bool s_initialized = false;
static usos_recovery_event_cb_t s_event_cb = NULL;

void usos_recovery_set_event_cb(usos_recovery_event_cb_t cb)
{
    s_event_cb = cb;
}

static void emit_recovery_event(uint8_t idx, const char *result_str, uint32_t now_ms)
{
    if (s_event_cb != NULL && idx < USOS_MAX_SENSORS) {
        s_event_cb(idx, &s_ctx[idx], result_str, now_ms);
    }
}

static void sync_policy_from_registry(uint8_t idx)
{
    const usos_sensor_entry_t *entry = usos_registry_get(idx);
    if (entry != NULL && entry->config != NULL) {
        s_policy[idx].task_restart_safe = entry->config->task_restart_safe;
    }
}

void usos_recovery_init(void)
{
    memset(s_ctx, 0, sizeof(s_ctx));
    memset(s_retry_bindings, 0, sizeof(s_retry_bindings));
    for (uint8_t i = 0U; i < USOS_MAX_SENSORS; ++i) {
        s_policy[i] = usos_recovery_default_policy();
        sync_policy_from_registry(i);
    }
    s_initialized = true;
}

void usos_recovery_set_policy(uint8_t sensor_index, const usos_recovery_policy_t *policy)
{
    if (!s_initialized) {
        usos_recovery_init();
    }
    if (sensor_index >= USOS_MAX_SENSORS || policy == NULL) {
        return;
    }
    s_policy[sensor_index] = *policy;
}

void usos_recovery_bind_retry_fn(uint8_t sensor_index, usos_recovery_retry_fn_t fn, void *ctx)
{
    if (!s_initialized) {
        usos_recovery_init();
    }
    if (sensor_index >= USOS_MAX_SENSORS || fn == NULL) {
        return;
    }
    s_retry_bindings[sensor_index].fn = fn;
    s_retry_bindings[sensor_index].ctx = ctx;
}

bool usos_recovery_is_fault_recoverable(usos_fault_type_t fault_type)
{
    switch (fault_type) {
        case USOS_FAULT_COMM_FAILURE:
        case USOS_FAULT_BUS_NACK:
        case USOS_FAULT_TIMEOUT:
        case USOS_FAULT_EXCESSIVE_LATENCY:
        case USOS_FAULT_MISSED_SAMPLES:
        case USOS_FAULT_NAN_VALUE:
        case USOS_FAULT_OUT_OF_RANGE:
        case USOS_FAULT_STUCK_VALUE:
        case USOS_FAULT_BUS_UNAVAILABLE:
            return true;
        default:
            return false;
    }
}

static void isolate_component(uint8_t idx, uint32_t now_ms, const char *reason)
{
    usos_recovery_ctx_t *ctx = &s_ctx[idx];
    ctx->state = USOS_REC_STATE_ISOLATED;
    ctx->current_tier = USOS_REC_TIER_ISOLATED;
    ctx->isolated = true;
    ctx->verify.active = false;

    usos_health_engine_notify_recovery_result(idx, false);

    usos_fault_event_t ev = {
        .timestamp_ms = now_ms,
        .component_id = idx,
        .domain = (uint8_t)USOS_OBS_SENSOR,
        .fault_type = (uint8_t)USOS_FAULT_COMPONENT_ISOLATED,
        .severity = (uint8_t)USOS_SEV_CRITICAL,
        .status_code = -1,
        .context_value = ctx->total_attempts
    };
    usos_fault_history_push(&ev);

    usos_pal_log("USOS_REC", "component=%u state=ISOLATED reason=%s attempts=%lu",
                 (unsigned)idx, reason != NULL ? reason : "EXHAUSTED",
                 (unsigned long)ctx->total_attempts);
    emit_recovery_event(idx, reason != NULL ? reason : "ISOLATED", now_ms);
}

static int execute_tier_action(uint8_t idx, usos_recovery_tier_t tier, uint32_t now_ms)
{
    const usos_sensor_entry_t *entry = usos_registry_get(idx);
    const usos_sensor_config_t *cfg = (entry != NULL) ? entry->config : NULL;
    int rc = -1;

    switch (tier) {
        case USOS_REC_TIER_RETRY:
            if (s_retry_bindings[idx].fn != NULL) {
                float val = 0.0f;
                rc = s_retry_bindings[idx].fn(&val, s_retry_bindings[idx].ctx);
                if (rc == 0) {
                    usos_registry_update_sample(idx, val, 0, now_ms);
                    usos_obs_event_t ev = {
                        .timestamp_ms = now_ms,
                        .status_code = 0,
                        .latency_us = 0U,
                        .value = val,
                        .component_id = idx,
                        .domain = (uint8_t)USOS_OBS_SENSOR,
                        .flags = 0U,
                        .channel_idx = 0U
                    };
                    usos_sensor_monitor_process(&ev);
                }
            }
            break;

        case USOS_REC_TIER_REINIT_DRIVER:
            if (cfg != NULL && cfg->reinit_fn != NULL) {
                rc = cfg->reinit_fn();
            }
            break;

        case USOS_REC_TIER_RESET_HW:
            if (cfg != NULL && cfg->hw_reset_fn != NULL) {
                rc = cfg->hw_reset_fn();
            } else if (cfg != NULL &&
                       (cfg->bus == USOS_BUS_I2C || cfg->bus == USOS_BUS_SPI || cfg->bus == USOS_BUS_UART)) {
                rc = usos_pal_bus_recover(cfg->bus, cfg->bus_port);
            }
            break;

        case USOS_REC_TIER_TASK_RESTART:
            if (s_policy[idx].task_restart_safe && cfg != NULL && cfg->task_restart_safe) {
                rc = usos_pal_task_restart_safe(idx);
            }
            break;

        default:
            rc = -1;
            break;
    }

    return rc;
}

static usos_recovery_tier_t next_escalation_tier(uint8_t idx, usos_recovery_ctx_t *ctx)
{
    const usos_recovery_policy_t *p = &s_policy[idx];
    const usos_sensor_entry_t *entry = usos_registry_get(idx);
    const usos_sensor_config_t *cfg = (entry != NULL) ? entry->config : NULL;

    if (ctx->current_tier == USOS_REC_TIER_RETRY) {
        if (ctx->retry_attempt < p->max_retries) {
            ctx->retry_attempt++;
            return USOS_REC_TIER_RETRY;
        }
        return (p->max_tier >= USOS_REC_TIER_REINIT_DRIVER)
                   ? USOS_REC_TIER_REINIT_DRIVER
                   : USOS_REC_TIER_ISOLATED;
    }

    if (ctx->current_tier == USOS_REC_TIER_REINIT_DRIVER) {
        return (p->max_tier >= USOS_REC_TIER_RESET_HW)
                   ? USOS_REC_TIER_RESET_HW
                   : USOS_REC_TIER_ISOLATED;
    }

    if (ctx->current_tier == USOS_REC_TIER_RESET_HW) {
        bool safe = p->task_restart_safe && cfg != NULL && cfg->task_restart_safe;
        if (safe && p->max_tier >= USOS_REC_TIER_TASK_RESTART) {
            return USOS_REC_TIER_TASK_RESTART;
        }
        return USOS_REC_TIER_ISOLATED;
    }

    return USOS_REC_TIER_ISOLATED;
}

static void run_step(uint8_t idx, uint32_t now_ms)
{
    usos_recovery_ctx_t *ctx = &s_ctx[idx];
    const usos_recovery_policy_t *p = &s_policy[idx];

    if (ctx->in_progress || ctx->isolated) {
        return;
    }
    if (ctx->current_tier >= USOS_REC_TIER_ISOLATED) {
        isolate_component(idx, now_ms, "TIERS_EXHAUSTED");
        return;
    }
    if (!usos_recovery_budget_consume(&ctx->budget, p, now_ms)) {
        isolate_component(idx, now_ms, "BUDGET_EXHAUSTED");
        return;
    }

    ctx->in_progress = true;
    ctx->state = USOS_REC_STATE_EXECUTING;
    ctx->last_action_ms = now_ms;
    ctx->total_attempts++;

    /* Invoke external driver/HW callback without holding any locks */
    int rc = execute_tier_action(idx, ctx->current_tier, now_ms);

    usos_pal_log("USOS_REC", "component=%u action=%s attempt=%u result=%s",
                 (unsigned)idx, usos_recovery_tier_str(ctx->current_tier),
                 (unsigned)ctx->retry_attempt, (rc == 0) ? "SUCCESS" : "FAILED");
    emit_recovery_event(idx, (rc == 0) ? "SUCCESS" : "FAILED", now_ms);

    if (rc == 0) {
        ctx->state = USOS_REC_STATE_VERIFYING;
        usos_recovery_verify_begin(&ctx->verify, idx, now_ms);
        if (ctx->current_tier == USOS_REC_TIER_RETRY) {
            /* Retry already recorded 1 valid observation; check immediate pass if verify_obs == 1 */
            ctx->verify.good_obs_count = 1U;
            if (ctx->verify.good_obs_count >= p->verify_required_obs) {
                ctx->verify.active = false;
                ctx->state = USOS_REC_STATE_IDLE;
                ctx->current_tier = USOS_REC_TIER_NONE;
                ctx->total_successes++;
                for (uint8_t k = 0U; k < 3U; ++k) {
                    usos_health_engine_notify_recovery_result(idx, true);
                }
                usos_pal_log("USOS_REC", "component=%u verification=PASSED state=HEALTHY",
                             (unsigned)idx);
                emit_recovery_event(idx, "VERIFY_PASSED", now_ms);
            }
        }
    } else {
        usos_recovery_tier_t nxt = next_escalation_tier(idx, ctx);
        if (nxt == USOS_REC_TIER_ISOLATED) {
            ctx->in_progress = false;
            isolate_component(idx, now_ms, "TIERS_EXHAUSTED");
            return;
        }
        ctx->current_tier = nxt;
        ctx->state = USOS_REC_STATE_COOLDOWN;
    }

    ctx->in_progress = false;
}

void usos_recovery_on_fault(uint8_t sensor_index, usos_fault_type_t fault_type, uint32_t now_ms)
{
    if (!s_initialized) {
        usos_recovery_init();
    }
    if (sensor_index >= usos_registry_count()) {
        return;
    }

    usos_recovery_ctx_t *ctx = &s_ctx[sensor_index];
    if (ctx->isolated || ctx->state != USOS_REC_STATE_IDLE) {
        return; /* Deduplicate: already recovering or isolated */
    }

    if (!usos_recovery_is_fault_recoverable(fault_type)) {
        isolate_component(sensor_index, now_ms, "NON_RECOVERABLE");
        return;
    }

    sync_policy_from_registry(sensor_index);
    ctx->trigger_fault = fault_type;
    ctx->current_tier = USOS_REC_TIER_RETRY;
    ctx->retry_attempt = 1U;
    usos_health_engine_enter_recovery(sensor_index);

    usos_pal_log("USOS_REC", "component=%u state=RECOVERY fault=%u",
                 (unsigned)sensor_index, (unsigned)fault_type);
    emit_recovery_event(sensor_index, "STARTED", now_ms);
    run_step(sensor_index, now_ms);
}

void usos_recovery_tick(uint32_t now_ms)
{
    if (!s_initialized) {
        return;
    }

    uint8_t count = usos_registry_count();
    for (uint8_t i = 0U; i < count; ++i) {
        usos_recovery_ctx_t *ctx = &s_ctx[i];
        const usos_recovery_policy_t *p = &s_policy[i];

        if (ctx->isolated || ctx->state == USOS_REC_STATE_IDLE) {
            continue;
        }

        if (ctx->state == USOS_REC_STATE_COOLDOWN) {
            if ((uint32_t)(now_ms - ctx->last_action_ms) >= p->cooldown_ms) {
                run_step(i, now_ms);
            }
        } else if (ctx->state == USOS_REC_STATE_VERIFYING) {
            int vrc = usos_recovery_verify_step(&ctx->verify, i, p, now_ms);
            if (vrc > 0) {
                ctx->state = USOS_REC_STATE_IDLE;
                ctx->current_tier = USOS_REC_TIER_NONE;
                ctx->total_successes++;
                for (uint8_t k = 0U; k < 3U; ++k) {
                    usos_health_engine_notify_recovery_result(i, true);
                }
                usos_pal_log("USOS_REC", "component=%u verification=PASSED state=HEALTHY",
                             (unsigned)i);
                emit_recovery_event(i, "VERIFY_PASSED", now_ms);
            } else if (vrc < 0) {
                usos_pal_log("USOS_REC", "component=%u verification=FAILED", (unsigned)i);
                emit_recovery_event(i, "VERIFY_FAILED", now_ms);
                usos_recovery_tier_t nxt = next_escalation_tier(i, ctx);
                if (nxt == USOS_REC_TIER_ISOLATED) {
                    isolate_component(i, now_ms, "VERIFY_FAILED");
                } else {
                    ctx->current_tier = nxt;
                    ctx->last_action_ms = now_ms;
                    ctx->state = USOS_REC_STATE_COOLDOWN;
                }
            }
        }
    }
}

bool usos_recovery_is_isolated(uint8_t sensor_index)
{
    if (sensor_index >= USOS_MAX_SENSORS) {
        return false;
    }
    return s_ctx[sensor_index].isolated;
}

const usos_recovery_ctx_t *usos_recovery_get_ctx(uint8_t sensor_index)
{
    if (sensor_index >= usos_registry_count()) {
        return NULL;
    }
    return &s_ctx[sensor_index];
}

const char *usos_recovery_state_str(usos_recovery_state_t state)
{
    switch (state) {
        case USOS_REC_STATE_IDLE:      return "IDLE";
        case USOS_REC_STATE_EXECUTING: return "EXECUTING";
        case USOS_REC_STATE_VERIFYING: return "VERIFYING";
        case USOS_REC_STATE_COOLDOWN:  return "COOLDOWN";
        case USOS_REC_STATE_ISOLATED:  return "ISOLATED";
        default:                       return "UNKNOWN";
    }
}

const char *usos_recovery_tier_str(usos_recovery_tier_t tier)
{
    switch (tier) {
        case USOS_REC_TIER_NONE:          return "NONE";
        case USOS_REC_TIER_RETRY:         return "RETRY";
        case USOS_REC_TIER_REINIT_DRIVER: return "REINIT_DRIVER";
        case USOS_REC_TIER_RESET_HW:      return "RESET_HW";
        case USOS_REC_TIER_TASK_RESTART:  return "TASK_RESTART";
        case USOS_REC_TIER_ISOLATED:      return "ISOLATED";
        default:                          return "UNKNOWN";
    }
}

uint32_t usos_recovery_static_ram(void)
{
    return (uint32_t)(sizeof(s_ctx) + sizeof(s_policy) +
                      sizeof(s_retry_bindings) + sizeof(s_initialized));
}
