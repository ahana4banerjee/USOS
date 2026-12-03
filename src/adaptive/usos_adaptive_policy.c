#include "usos_adaptive_internal.h"
#include "usos_observation.h"
#include "usos_health_engine.h"
#include "usos_fault_history.h"
#include "usos_fault_detector.h"
#include <stddef.h>

static uint32_t clamp_u32(uint32_t val, uint32_t lo, uint32_t hi)
{
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

static uint32_t step_up_interval(uint32_t cur_ms, uint8_t pct, uint32_t max_ms)
{
    if (cur_ms >= max_ms) {
        return max_ms;
    }
    uint64_t delta = ((uint64_t)cur_ms * (uint64_t)pct) / 100ULL;
    if (delta == 0ULL) {
        delta = 1ULL;
    }
    uint64_t next = (uint64_t)cur_ms + delta;
    if (next > (uint64_t)max_ms) {
        return max_ms;
    }
    return (uint32_t)next;
}

static uint32_t step_down_interval(uint32_t cur_ms, uint8_t pct, uint32_t min_ms)
{
    if (cur_ms <= min_ms) {
        return min_ms;
    }
    uint64_t delta = ((uint64_t)cur_ms * (uint64_t)pct) / 100ULL;
    if (delta == 0ULL) {
        delta = 1ULL;
    }
    if ((uint64_t)cur_ms <= delta || ((uint64_t)cur_ms - delta) < (uint64_t)min_ms) {
        return min_ms;
    }
    return (uint32_t)((uint64_t)cur_ms - delta);
}

static uint32_t float_roc_to_milli(float roc)
{
    if (roc != roc || roc <= 0.0f) {
        return 0U;
    }
    if (roc >= 4000000.0f) {
        return 4000000000U;
    }
    return (uint32_t)(roc * 1000.0f);
}

static uint8_t count_recent_sensor_faults(uint8_t sensor_index, uint32_t now_ms,
                                          uint32_t window_ms)
{
    uint32_t n = usos_fault_history_count();
    uint8_t recent = 0U;
    for (uint32_t i = 0U; i < n; ++i) {
        usos_fault_event_t ev;
        if (!usos_fault_history_get(i, &ev)) {
            continue;
        }
        if (ev.domain == (uint8_t)USOS_OBS_SENSOR && ev.component_id == sensor_index) {
            if ((uint32_t)(now_ms - ev.timestamp_ms) <= window_ms) {
                if (recent < 255U) {
                    recent++;
                }
            }
        }
    }
    return recent;
}

void usos_adaptive_resolve_bounds(const usos_sensor_config_t *cfg,
                                  uint32_t *out_min_ms,
                                  uint32_t *out_max_ms,
                                  uint32_t *out_required_ms)
{
    if (cfg == NULL) {
        *out_min_ms = 500U;
        *out_max_ms = 5000U;
        *out_required_ms = 1000U;
        return;
    }

    uint32_t min_ms = (cfg->min_rate_ms > 0U) ? cfg->min_rate_ms : 100U;
    uint32_t max_ms = (cfg->max_rate_ms > 0U) ? cfg->max_rate_ms : min_ms;
    if (min_ms > max_ms) {
        uint32_t tmp = min_ms;
        min_ms = max_ms;
        max_ms = tmp;
    }
    uint32_t req_ms = (cfg->required_rate_ms > 0U) ? cfg->required_rate_ms : min_ms;

    *out_min_ms = min_ms;
    *out_max_ms = max_ms;
    *out_required_ms = req_ms;
}

usos_adaptive_policy_config_t usos_adaptive_default_policy(void)
{
    usos_adaptive_policy_config_t p = {
        .decision_period_ms = (uint32_t)USOS_ADAPT_DECISION_PERIOD_MS,
        .roc_moderate_milli_per_s = 1000U, /* 1.0 units/s */
        .roc_rapid_milli_per_s = 5000U,    /* 5.0 units/s */
        .step_up_pct = 25U,
        .step_down_pct = 50U,
        .stable_streak_required = (uint8_t)USOS_ADAPT_STABLE_STREAK,
        .rapid_streak_required = 2U,
        .recovery_hold_ticks = 2U,
        .fault_window_ms = 15000U,
        .fault_burst_threshold = 2U,
        .cpu_high_permille = (uint16_t)USOS_ADAPT_CPU_HIGH_PERMILLE,
        .heap_low_bytes = (uint32_t)USOS_ADAPT_HEAP_LOW_BYTES
    };
    return p;
}

usos_adaptive_decision_t usos_adaptive_policy_evaluate(
    uint8_t sensor_index,
    const usos_sensor_config_t *cfg,
    usos_adaptive_sensor_state_t *st,
    const usos_adaptive_policy_config_t *policy,
    uint32_t now_ms)
{
    uint32_t eff_min = 0U, eff_max = 0U, eff_req = 0U;
    usos_adaptive_resolve_bounds(cfg, &eff_min, &eff_max, &eff_req);

    usos_adaptive_decision_t dec = {
        .new_interval_ms = clamp_u32(st->current_interval_ms, eff_min, eff_max),
        .new_mode = st->mode,
        .reason = st->last_reason,
        .roc_class = USOS_ADAPT_ROC_STABLE,
        .res_class = USOS_ADAPT_RES_NORMAL
    };

    /* Strict fixed-rate enforcement when adaptive_allowed == false */
    if (cfg == NULL || !cfg->adaptive_allowed) {
        dec.new_interval_ms = eff_req;
        dec.new_mode = USOS_ADAPT_MODE_FIXED;
        dec.reason = USOS_ADAPT_REASON_FIXED_RATE;
        return dec;
    }

    const usos_sensor_stats_t *s_stats = usos_observation_get_sensor(sensor_index);
    const usos_component_health_t *comp = usos_health_engine_get_component(sensor_index);
    const usos_runtime_stats_t *rt = usos_observation_get_runtime();

    /* 1. Classify Rate of Change */
    if (s_stats != NULL && s_stats->has_reading) {
        uint32_t roc_milli = float_roc_to_milli(s_stats->rate_of_change);
        if (roc_milli >= policy->roc_rapid_milli_per_s) {
            dec.roc_class = USOS_ADAPT_ROC_RAPID;
        } else if (roc_milli >= policy->roc_moderate_milli_per_s) {
            dec.roc_class = USOS_ADAPT_ROC_MODERATE;
        }
    }

    /* 2. Classify Resource Pressure */
    if (rt != NULL) {
        bool cpu_high = (rt->total_cpu_permille != 0xFFFFU &&
                         rt->total_cpu_permille >= policy->cpu_high_permille);
        bool heap_low = (rt->free_heap_bytes > 0U &&
                         rt->free_heap_bytes <= policy->heap_low_bytes);
        if (cpu_high && heap_low) {
            dec.res_class = USOS_ADAPT_RES_CRITICAL;
        } else if (heap_low) {
            dec.res_class = USOS_ADAPT_RES_HEAP_LOW;
        } else if (cpu_high) {
            dec.res_class = USOS_ADAPT_RES_CPU_HIGH;
        }
    }

    /* 3. Inspect Health State & Fault History */
    usos_health_state_t hstate = (comp != NULL) ? comp->state : USOS_HEALTH_HEALTHY;
    uint32_t active_mask = usos_fault_detector_active_mask(sensor_index);
    uint8_t recent_faults = count_recent_sensor_faults(sensor_index, now_ms, policy->fault_window_ms);
    uint32_t cur = dec.new_interval_ms;

    /* Priority 1: FAULT -> Immediate diagnostic sampling */
    if (hstate == USOS_HEALTH_FAULT) {
        st->stable_streak = 0U;
        st->rapid_streak = 0U;
        st->recovery_ticks = 0U;
        dec.new_mode = USOS_ADAPT_MODE_DIAGNOSTIC;
        dec.new_interval_ms = eff_min;
        dec.reason = USOS_ADAPT_REASON_FAULT_DIAGNOSTIC;
        return dec;
    }

    /* Priority 2: RECOVERY -> Hold diagnostic rate briefly, then gradually restore */
    if (hstate == USOS_HEALTH_RECOVERY) {
        st->stable_streak = 0U;
        st->rapid_streak = 0U;
        if (st->recovery_ticks < policy->recovery_hold_ticks) {
            st->recovery_ticks++;
            dec.new_mode = USOS_ADAPT_MODE_DIAGNOSTIC;
            dec.new_interval_ms = eff_min;
        } else {
            dec.new_mode = USOS_ADAPT_MODE_NORMAL;
            dec.new_interval_ms = step_up_interval(cur, policy->step_up_pct, eff_max);
        }
        dec.reason = USOS_ADAPT_REASON_RECOVERY_RESTORE;
        return dec;
    }

    st->recovery_ticks = 0U;

    /* Priority 3: DEGRADED health -> Increase observation frequency */
    if (hstate == USOS_HEALTH_DEGRADED) {
        st->stable_streak = 0U;
        dec.new_mode = (active_mask != 0U) ? USOS_ADAPT_MODE_DIAGNOSTIC
                                           : USOS_ADAPT_MODE_HIGH_ACTIVITY;
        dec.new_interval_ms = step_down_interval(cur, policy->step_down_pct, eff_min);
        dec.reason = USOS_ADAPT_REASON_DEGRADED_HEALTH;
        return dec;
    }

    /* Priority 4: Recent repeated faults while HEALTHY (avoid latched-fault spam) */
    uint32_t fault_total = usos_fault_history_total_recorded();
    if (recent_faults >= policy->fault_burst_threshold &&
        (fault_total != st->last_seen_fault_total || st->mode == USOS_ADAPT_MODE_DIAGNOSTIC)) {
        st->last_seen_fault_total = fault_total;
        st->stable_streak = 0U;
        dec.new_mode = USOS_ADAPT_MODE_DIAGNOSTIC;
        dec.new_interval_ms = step_down_interval(cur, policy->step_down_pct, eff_min);
        dec.reason = USOS_ADAPT_REASON_RECENT_FAULTS;
        return dec;
    }

    /* Priority 5: Rapid signal change (with hysteresis streak) */
    if (dec.roc_class == USOS_ADAPT_ROC_RAPID) {
        st->stable_streak = 0U;
        if (st->rapid_streak < 255U) {
            st->rapid_streak++;
        }
        if (st->rapid_streak >= policy->rapid_streak_required) {
            dec.new_mode = USOS_ADAPT_MODE_HIGH_ACTIVITY;
            dec.new_interval_ms = step_down_interval(cur, policy->step_down_pct, eff_min);
            dec.reason = USOS_ADAPT_REASON_RAPID_CHANGE;
        }
        return dec;
    }

    st->rapid_streak = 0U;

    /* Priority 6: Resource pressure on HEALTHY non-faulted sensors */
    if (dec.res_class != USOS_ADAPT_RES_NORMAL) {
        st->stable_streak = 0U;
        dec.new_mode = USOS_ADAPT_MODE_RESOURCE_CONSTRAINED;
        dec.new_interval_ms = step_up_interval(cur, policy->step_up_pct, eff_max);
        dec.reason = (dec.res_class == USOS_ADAPT_RES_HEAP_LOW ||
                      dec.res_class == USOS_ADAPT_RES_CRITICAL)
                         ? USOS_ADAPT_REASON_HEAP_PRESSURE
                         : USOS_ADAPT_REASON_CPU_PRESSURE;
        return dec;
    }

    /* Priority 7: Moderate change -> maintain current interval in NORMAL mode */
    if (dec.roc_class == USOS_ADAPT_ROC_MODERATE) {
        st->stable_streak = 0U;
        dec.new_mode = USOS_ADAPT_MODE_NORMAL;
        dec.reason = USOS_ADAPT_REASON_MODERATE_CHANGE;
        return dec;
    }

    /* Priority 8: Stable + HEALTHY -> gradual back-off after hysteresis streak */
    if (st->stable_streak < 255U) {
        st->stable_streak++;
    }
    if (st->stable_streak >= policy->stable_streak_required) {
        dec.new_mode = USOS_ADAPT_MODE_STABLE;
        dec.new_interval_ms = step_up_interval(cur, policy->step_up_pct, eff_max);
        dec.reason = USOS_ADAPT_REASON_STABLE_SIGNAL;
    } else if (st->mode == USOS_ADAPT_MODE_DIAGNOSTIC ||
               st->mode == USOS_ADAPT_MODE_HIGH_ACTIVITY ||
               st->mode == USOS_ADAPT_MODE_RESOURCE_CONSTRAINED) {
        dec.new_mode = USOS_ADAPT_MODE_NORMAL;
        dec.reason = USOS_ADAPT_REASON_STABLE_SIGNAL;
    }

    return dec;
}
