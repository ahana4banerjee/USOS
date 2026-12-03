#include "usos_adaptive_internal.h"
#include "usos_health_engine.h"
#include "usos_pal_rtos.h"
#include <stddef.h>
#include <string.h>

static usos_adaptive_policy_config_t s_policy;
static usos_adaptive_sensor_state_t s_sensors[USOS_MAX_SENSORS];
static usos_adaptive_trace_event_t s_trace[USOS_ADAPT_TRACE_SIZE];
static uint32_t s_trace_head = 0U;
static uint32_t s_trace_count = 0U;
static uint32_t s_trace_total = 0U;
static bool s_initialized = false;

static void push_trace_event(uint8_t idx, uint32_t now_ms,
                             const usos_adaptive_sensor_state_t *prev_st,
                             const usos_adaptive_decision_t *dec)
{
    const usos_component_health_t *comp = usos_health_engine_get_component(idx);
    usos_adaptive_trace_event_t ev = {
        .timestamp_ms = now_ms,
        .sensor_index = idx,
        .prev_mode = (uint8_t)prev_st->mode,
        .new_mode = (uint8_t)dec->new_mode,
        .health_state = (comp != NULL) ? (uint8_t)comp->state : (uint8_t)USOS_HEALTH_HEALTHY,
        .roc_class = (uint8_t)dec->roc_class,
        .res_class = (uint8_t)dec->res_class,
        .reason = (uint8_t)dec->reason,
        .reserved = 0U,
        .old_interval_ms = prev_st->current_interval_ms,
        .new_interval_ms = dec->new_interval_ms
    };

    s_trace[s_trace_head] = ev;
    s_trace_head = (s_trace_head + 1U) % (uint32_t)USOS_ADAPT_TRACE_SIZE;
    if (s_trace_count < (uint32_t)USOS_ADAPT_TRACE_SIZE) {
        s_trace_count++;
    }
    s_trace_total++;

    const usos_sensor_entry_t *entry = usos_registry_get(idx);
    const char *name = (entry != NULL && entry->config != NULL && entry->config->id != NULL)
                           ? entry->config->id
                           : "unknown";
    usos_pal_log("USOS_ADAPT", "sensor=%s old=%lums new=%lums mode=%s reason=%s",
                 name,
                 (unsigned long)prev_st->current_interval_ms,
                 (unsigned long)dec->new_interval_ms,
                 usos_adaptive_mode_str(dec->new_mode),
                 usos_adaptive_reason_str(dec->reason));
}

static void apply_decision(uint8_t idx, uint32_t now_ms, bool force_eval)
{
    usos_sensor_entry_t *entry = usos_registry_get(idx);
    if (entry == NULL || entry->config == NULL) {
        return;
    }

    usos_adaptive_sensor_state_t *st = &s_sensors[idx];
    if (!force_eval && st->last_decision_ms != 0U &&
        (uint32_t)(now_ms - st->last_decision_ms) < s_policy.decision_period_ms) {
        return;
    }
    st->last_decision_ms = now_ms;

    usos_adaptive_sensor_state_t prev = *st;
    usos_adaptive_decision_t dec =
        usos_adaptive_policy_evaluate(idx, entry->config, st, &s_policy, now_ms);

    bool changed = (dec.new_interval_ms != prev.current_interval_ms) ||
                   (dec.new_mode != prev.mode);

    st->mode = dec.new_mode;
    st->last_reason = dec.reason;
    st->roc_class = dec.roc_class;
    st->res_class = dec.res_class;
    st->current_interval_ms = dec.new_interval_ms;
    entry->current_interval_ms = dec.new_interval_ms;

    if (changed) {
        st->adaptation_count++;
        push_trace_event(idx, now_ms, &prev, &dec);
    }
}

void usos_adaptive_init(const usos_adaptive_policy_config_t *policy)
{
    memset(s_sensors, 0, sizeof(s_sensors));
    memset(s_trace, 0, sizeof(s_trace));
    s_trace_head = 0U;
    s_trace_count = 0U;
    s_trace_total = 0U;
    s_policy = (policy != NULL) ? *policy : usos_adaptive_default_policy();

    uint8_t count = usos_registry_count();
    for (uint8_t i = 0U; i < count; ++i) {
        usos_sensor_entry_t *entry = usos_registry_get(i);
        if (entry == NULL || entry->config == NULL) {
            continue;
        }
        uint32_t eff_min = 0U, eff_max = 0U, eff_req = 0U;
        usos_adaptive_resolve_bounds(entry->config, &eff_min, &eff_max, &eff_req);
        if (!entry->config->adaptive_allowed) {
            s_sensors[i].mode = USOS_ADAPT_MODE_FIXED;
            s_sensors[i].last_reason = USOS_ADAPT_REASON_FIXED_RATE;
            s_sensors[i].current_interval_ms = eff_req;
            entry->current_interval_ms = eff_req;
        } else {
            s_sensors[i].mode = USOS_ADAPT_MODE_NORMAL;
            s_sensors[i].last_reason = USOS_ADAPT_REASON_INIT;
            uint32_t init_ms = entry->current_interval_ms;
            if (init_ms < eff_min || init_ms > eff_max) {
                init_ms = eff_min;
            }
            s_sensors[i].current_interval_ms = init_ms;
            entry->current_interval_ms = init_ms;
        }
    }
    s_initialized = true;
}

void usos_adaptive_set_policy(const usos_adaptive_policy_config_t *policy)
{
    if (!s_initialized) {
        usos_adaptive_init(policy);
        return;
    }
    if (policy != NULL) {
        s_policy = *policy;
    }
}

void usos_adaptive_on_sensor_event(uint8_t sensor_index, uint32_t now_ms)
{
    if (!s_initialized || sensor_index >= usos_registry_count()) {
        return;
    }
    const usos_component_health_t *comp = usos_health_engine_get_component(sensor_index);
    if (comp != NULL &&
        (comp->state == USOS_HEALTH_FAULT ||
         comp->state == USOS_HEALTH_DEGRADED ||
         comp->state == USOS_HEALTH_RECOVERY)) {
        apply_decision(sensor_index, now_ms, true);
    }
}

void usos_adaptive_tick(uint32_t now_ms)
{
    if (!s_initialized) {
        return;
    }
    uint8_t count = usos_registry_count();
    for (uint8_t i = 0U; i < count; ++i) {
        apply_decision(i, now_ms, false);
    }
}

const usos_adaptive_sensor_state_t *usos_adaptive_get_sensor(uint8_t sensor_index)
{
    if (!s_initialized || sensor_index >= usos_registry_count()) {
        return NULL;
    }
    return &s_sensors[sensor_index];
}

uint32_t usos_adaptive_get_interval_ms(uint8_t sensor_index)
{
    const usos_sensor_entry_t *entry = usos_registry_get(sensor_index);
    if (entry == NULL) {
        return 0U;
    }
    return entry->current_interval_ms;
}

uint32_t usos_adaptive_trace_count(void)
{
    return s_trace_count;
}

uint32_t usos_adaptive_trace_total(void)
{
    return s_trace_total;
}

bool usos_adaptive_trace_get(uint32_t chronological_idx,
                             usos_adaptive_trace_event_t *out_event)
{
    if (out_event == NULL || chronological_idx >= s_trace_count) {
        return false;
    }
    uint32_t start = (s_trace_count < (uint32_t)USOS_ADAPT_TRACE_SIZE)
                         ? 0U
                         : s_trace_head;
    uint32_t idx = (start + chronological_idx) % (uint32_t)USOS_ADAPT_TRACE_SIZE;
    *out_event = s_trace[idx];
    return true;
}

const char *usos_adaptive_mode_str(usos_adaptive_mode_t mode)
{
    switch (mode) {
        case USOS_ADAPT_MODE_NORMAL:               return "NORMAL";
        case USOS_ADAPT_MODE_STABLE:               return "STABLE";
        case USOS_ADAPT_MODE_HIGH_ACTIVITY:        return "HIGH_ACTIVITY";
        case USOS_ADAPT_MODE_DIAGNOSTIC:           return "DIAGNOSTIC";
        case USOS_ADAPT_MODE_RESOURCE_CONSTRAINED: return "RESOURCE_CONSTRAINED";
        case USOS_ADAPT_MODE_FIXED:                return "FIXED";
        default:                                   return "UNKNOWN";
    }
}

const char *usos_adaptive_reason_str(usos_adaptive_reason_t reason)
{
    switch (reason) {
        case USOS_ADAPT_REASON_INIT:             return "INIT";
        case USOS_ADAPT_REASON_FIXED_RATE:       return "FIXED_RATE";
        case USOS_ADAPT_REASON_STABLE_SIGNAL:    return "STABLE_SIGNAL";
        case USOS_ADAPT_REASON_MODERATE_CHANGE:  return "MODERATE_CHANGE";
        case USOS_ADAPT_REASON_RAPID_CHANGE:     return "RAPID_CHANGE";
        case USOS_ADAPT_REASON_DEGRADED_HEALTH:  return "DEGRADED_HEALTH";
        case USOS_ADAPT_REASON_FAULT_DIAGNOSTIC: return "FAULT_DIAGNOSTIC";
        case USOS_ADAPT_REASON_RECENT_FAULTS:    return "RECENT_FAULTS";
        case USOS_ADAPT_REASON_RECOVERY_RESTORE: return "RECOVERY_RESTORE";
        case USOS_ADAPT_REASON_CPU_PRESSURE:     return "CPU_PRESSURE";
        case USOS_ADAPT_REASON_HEAP_PRESSURE:    return "HEAP_PRESSURE";
        default:                                 return "UNKNOWN";
    }
}

uint32_t usos_adaptive_static_ram(void)
{
    return (uint32_t)(sizeof(s_policy) +
                      sizeof(s_sensors) +
                      sizeof(s_trace) +
                      sizeof(s_trace_head) +
                      sizeof(s_trace_count) +
                      sizeof(s_trace_total) +
                      sizeof(s_initialized));
}
