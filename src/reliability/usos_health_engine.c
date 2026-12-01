#include "usos_health_engine.h"
#include "usos_observation.h"
#include "usos_registry.h"
#include <stddef.h>
#include <string.h>

static usos_health_config_t s_cfg;
static bool s_cfg_initialized = false;
static usos_component_health_t s_comp_health[USOS_MAX_SENSORS];
static usos_system_health_t s_sys_health;

usos_health_config_t usos_health_default_config(void)
{
    usos_health_config_t cfg = {
        .weight_comm = 35U,
        .weight_validity = 25U,
        .weight_latency = 15U,
        .weight_freshness = 15U,
        .weight_runtime = 5U,
        .weight_memory = 5U,
        .healthy_to_degraded_score = 80U,
        .degraded_to_healthy_score = 85U,
        .degraded_to_fault_score = 50U,
        .consecutive_bad_for_degraded = 2U,
        .consecutive_bad_for_fault = 3U,
        .consecutive_good_for_healthy = 3U,
        .latency_warn_us = 10000U,
        .latency_fault_us = 50000U,
        .heap_warn_bytes = 32768U,
        .heap_crit_bytes = 16384U,
        .stack_warn_bytes = 256U
    };
    return cfg;
}

void usos_health_engine_init(const usos_health_config_t *cfg)
{
    s_cfg = (cfg != NULL) ? *cfg : usos_health_default_config();
    s_cfg_initialized = true;
    memset(s_comp_health, 0, sizeof(s_comp_health));
    for (uint8_t i = 0U; i < USOS_MAX_SENSORS; ++i) {
        s_comp_health[i].state = USOS_HEALTH_HEALTHY;
        s_comp_health[i].score = 100U;
        s_comp_health[i].factors = (usos_health_factors_t){100U, 100U, 100U, 100U, 100U, 100U};
    }
    memset(&s_sys_health, 0, sizeof(s_sys_health));
    s_sys_health.state = USOS_HEALTH_HEALTHY;
    s_sys_health.score = 100U;
    s_sys_health.factors = (usos_health_factors_t){100U, 100U, 100U, 100U, 100U, 100U};
}

void usos_health_engine_set_config(const usos_health_config_t *cfg)
{
    if (cfg != NULL) {
        s_cfg = *cfg;
    }
}

static uint8_t clamp_u8(int32_t val)
{
    if (val < 0) {
        return 0U;
    }
    if (val > 100) {
        return 100U;
    }
    return (uint8_t)val;
}

static uint8_t calc_comm_score(const usos_sensor_stats_t *st)
{
    if (st->total_reads == 0U) {
        return 100U;
    }
    int32_t rate = (int32_t)((st->success_reads * 100U) / st->total_reads);
    int32_t penalty = (int32_t)(st->consecutive_errors * 40U);
    return clamp_u8(rate - penalty);
}

static uint8_t calc_validity_score(const usos_sensor_stats_t *st)
{
    uint32_t stuck_excess = (st->stuck_count >= 3U) ? (st->stuck_count - 2U) : 0U;
    int32_t penalty = (int32_t)((uint32_t)st->recent_nan_count * 40U +
                                (uint32_t)st->recent_oor_count * 25U +
                                stuck_excess * 20U);
    return clamp_u8(100 - penalty);
}

static uint8_t calc_latency_score(const usos_sensor_stats_t *st)
{
    if (st->total_reads == 0U || st->avg_latency_us <= s_cfg.latency_warn_us) {
        return 100U;
    }
    if (st->avg_latency_us >= s_cfg.latency_fault_us) {
        return 20U;
    }
    uint32_t span = s_cfg.latency_fault_us - s_cfg.latency_warn_us;
    uint32_t over = st->avg_latency_us - s_cfg.latency_warn_us;
    return clamp_u8(100 - (int32_t)((over * 80U) / (span > 0U ? span : 1U)));
}

static uint8_t calc_freshness_score(const usos_sensor_stats_t *st)
{
    int32_t penalty = (int32_t)(st->missed_samples * 20U);
    return clamp_u8(100 - penalty);
}

static void calc_system_rt_mem_scores(uint8_t *out_rt, uint8_t *out_mem)
{
    const usos_runtime_stats_t *rt = usos_observation_get_runtime();
    if (rt == NULL || rt->timestamp_ms == 0U) {
        *out_rt = 100U;
        *out_mem = 100U;
        return;
    }

    int32_t rt_score = 100;
    if (rt->wdt_status != 0) {
        rt_score -= 60;
    }
    if (rt->total_cpu_permille != 0xFFFFU && rt->total_cpu_permille > 950U) {
        rt_score -= 25;
    }
    for (uint8_t i = 0U; i < rt->tracked_count; ++i) {
        if (rt->tasks[i].stack_hwm_bytes > 0U &&
            rt->tasks[i].stack_hwm_bytes < s_cfg.stack_warn_bytes) {
            rt_score -= 25;
            break;
        }
    }

    int32_t mem_score = 100;
    if (rt->free_heap_bytes > 0U) {
        if (rt->free_heap_bytes < s_cfg.heap_crit_bytes) {
            mem_score = 10;
        } else if (rt->free_heap_bytes < s_cfg.heap_warn_bytes) {
            mem_score = 50;
        }
    }

    *out_rt = clamp_u8(rt_score);
    *out_mem = clamp_u8(mem_score);
}

static uint8_t weighted_score(const usos_health_factors_t *f)
{
    uint32_t wsum = (uint32_t)s_cfg.weight_comm + s_cfg.weight_validity +
                    s_cfg.weight_latency + s_cfg.weight_freshness +
                    s_cfg.weight_runtime + s_cfg.weight_memory;
    if (wsum == 0U) {
        return 100U;
    }
    uint32_t acc = (uint32_t)f->comm_success_score * s_cfg.weight_comm +
                   (uint32_t)f->validity_score * s_cfg.weight_validity +
                   (uint32_t)f->latency_score * s_cfg.weight_latency +
                   (uint32_t)f->freshness_score * s_cfg.weight_freshness +
                   (uint32_t)f->runtime_score * s_cfg.weight_runtime +
                   (uint32_t)f->memory_score * s_cfg.weight_memory;
    return clamp_u8((int32_t)(acc / wsum));
}

static void update_state_hysteresis(usos_component_health_t *h, bool critical_fault)
{
    h->critical_fault_active = critical_fault;

    switch (h->state) {
        case USOS_HEALTH_HEALTHY:
            if (critical_fault || h->score < s_cfg.degraded_to_fault_score) {
                h->bad_streak++;
                h->good_streak = 0U;
                if (critical_fault || h->bad_streak >= s_cfg.consecutive_bad_for_fault) {
                    h->state = USOS_HEALTH_FAULT;
                    h->bad_streak = 0U;
                } else if (h->bad_streak >= s_cfg.consecutive_bad_for_degraded) {
                    h->state = USOS_HEALTH_DEGRADED;
                }
            } else if (h->score < s_cfg.healthy_to_degraded_score) {
                h->bad_streak++;
                h->good_streak = 0U;
                if (h->bad_streak >= s_cfg.consecutive_bad_for_degraded) {
                    h->state = USOS_HEALTH_DEGRADED;
                    h->bad_streak = 0U;
                }
            } else {
                h->bad_streak = 0U;
            }
            break;

        case USOS_HEALTH_DEGRADED:
            if (critical_fault || h->score < s_cfg.degraded_to_fault_score) {
                h->bad_streak++;
                h->good_streak = 0U;
                if (critical_fault || h->bad_streak >= s_cfg.consecutive_bad_for_fault) {
                    h->state = USOS_HEALTH_FAULT;
                    h->bad_streak = 0U;
                }
            } else if (h->score >= s_cfg.degraded_to_healthy_score) {
                h->good_streak++;
                h->bad_streak = 0U;
                if (h->good_streak >= s_cfg.consecutive_good_for_healthy) {
                    h->state = USOS_HEALTH_HEALTHY;
                    h->good_streak = 0U;
                }
            } else {
                h->bad_streak = 0U;
                h->good_streak = 0U;
            }
            break;

        case USOS_HEALTH_FAULT:
            if (!critical_fault && h->score >= s_cfg.degraded_to_healthy_score) {
                h->good_streak++;
                if (h->good_streak >= s_cfg.consecutive_good_for_healthy) {
                    h->state = USOS_HEALTH_HEALTHY;
                    h->good_streak = 0U;
                }
            } else {
                h->good_streak = 0U;
            }
            break;

        case USOS_HEALTH_RECOVERY:
            if (critical_fault) {
                h->state = USOS_HEALTH_FAULT;
                h->good_streak = 0U;
            }
            break;

        default:
            h->state = USOS_HEALTH_FAULT;
            break;
    }
}

void usos_health_engine_eval_sensor(uint8_t sensor_index, bool critical_fault)
{
    if (!s_cfg_initialized) {
        usos_health_engine_init(NULL);
    }
    if (sensor_index >= usos_registry_count()) {
        return;
    }

    const usos_sensor_stats_t *st = usos_observation_get_sensor(sensor_index);
    usos_component_health_t *h = &s_comp_health[sensor_index];

    if (st != NULL) {
        h->factors.comm_success_score = calc_comm_score(st);
        h->factors.latency_score = calc_latency_score(st);
        h->factors.freshness_score = calc_freshness_score(st);
        h->factors.validity_score = calc_validity_score(st);
    }
    calc_system_rt_mem_scores(&h->factors.runtime_score, &h->factors.memory_score);
    h->score = weighted_score(&h->factors);
    update_state_hysteresis(h, critical_fault);

    usos_sensor_entry_t *entry = usos_registry_get(sensor_index);
    if (entry != NULL) {
        entry->state = h->state;
        entry->health_score = h->score;
    }
}

void usos_health_engine_eval_system(void)
{
    if (!s_cfg_initialized) {
        usos_health_engine_init(NULL);
    }
    uint8_t count = usos_registry_count();
    uint8_t rt_s = 100U, mem_s = 100U;
    calc_system_rt_mem_scores(&rt_s, &mem_s);

    if (count == 0U) {
        s_sys_health.factors = (usos_health_factors_t){100U, 100U, 100U, 100U, rt_s, mem_s};
        s_sys_health.score = weighted_score(&s_sys_health.factors);
        s_sys_health.degraded_components = 0U;
        s_sys_health.faulted_components = 0U;
        s_sys_health.state = (s_sys_health.score < s_cfg.degraded_to_fault_score)
                                 ? USOS_HEALTH_FAULT
                                 : ((s_sys_health.score < s_cfg.healthy_to_degraded_score)
                                        ? USOS_HEALTH_DEGRADED
                                        : USOS_HEALTH_HEALTHY);
        return;
    }

    uint32_t sum_comm = 0U, sum_lat = 0U, sum_fresh = 0U, sum_val = 0U, sum_score = 0U;
    uint8_t deg = 0U, flt = 0U, rec = 0U;

    for (uint8_t i = 0U; i < count; ++i) {
        const usos_component_health_t *ch = &s_comp_health[i];
        sum_comm += ch->factors.comm_success_score;
        sum_lat += ch->factors.latency_score;
        sum_fresh += ch->factors.freshness_score;
        sum_val += ch->factors.validity_score;
        sum_score += ch->score;
        if (ch->state == USOS_HEALTH_DEGRADED) {
            deg++;
        } else if (ch->state == USOS_HEALTH_FAULT) {
            flt++;
        } else if (ch->state == USOS_HEALTH_RECOVERY) {
            rec++;
        }
    }

    s_sys_health.factors.comm_success_score = (uint8_t)(sum_comm / count);
    s_sys_health.factors.latency_score = (uint8_t)(sum_lat / count);
    s_sys_health.factors.freshness_score = (uint8_t)(sum_fresh / count);
    s_sys_health.factors.validity_score = (uint8_t)(sum_val / count);
    s_sys_health.factors.runtime_score = rt_s;
    s_sys_health.factors.memory_score = mem_s;
    s_sys_health.score = clamp_u8((int32_t)(sum_score / count));
    s_sys_health.degraded_components = deg;
    s_sys_health.faulted_components = flt;

    if (flt > 0U || s_sys_health.score < s_cfg.degraded_to_fault_score ||
        rt_s <= 40U || mem_s <= 10U) {
        s_sys_health.state = USOS_HEALTH_FAULT;
    } else if (rec > 0U) {
        s_sys_health.state = USOS_HEALTH_RECOVERY;
    } else if (deg > 0U || s_sys_health.score < s_cfg.healthy_to_degraded_score ||
               rt_s < 80U || mem_s < 80U) {
        s_sys_health.state = USOS_HEALTH_DEGRADED;
    } else {
        s_sys_health.state = USOS_HEALTH_HEALTHY;
    }
}

void usos_health_engine_enter_recovery(uint8_t sensor_index)
{
    if (sensor_index >= usos_registry_count()) {
        return;
    }
    s_comp_health[sensor_index].state = USOS_HEALTH_RECOVERY;
    s_comp_health[sensor_index].good_streak = 0U;
    s_comp_health[sensor_index].bad_streak = 0U;
    usos_sensor_entry_t *entry = usos_registry_get(sensor_index);
    if (entry != NULL) {
        entry->state = USOS_HEALTH_RECOVERY;
    }
}

void usos_health_engine_notify_recovery_result(uint8_t sensor_index, bool success)
{
    if (sensor_index >= usos_registry_count()) {
        return;
    }
    usos_component_health_t *h = &s_comp_health[sensor_index];
    usos_sensor_entry_t *entry = usos_registry_get(sensor_index);

    if (success) {
        h->good_streak++;
        if (h->good_streak >= s_cfg.consecutive_good_for_healthy) {
            h->state = USOS_HEALTH_HEALTHY;
            h->good_streak = 0U;
            h->critical_fault_active = false;
        }
        if (entry != NULL) {
            entry->recovery_count++;
            entry->state = h->state;
        }
    } else {
        h->state = USOS_HEALTH_FAULT;
        h->good_streak = 0U;
        if (entry != NULL) {
            entry->state = USOS_HEALTH_FAULT;
        }
    }
}

const usos_component_health_t *usos_health_engine_get_component(uint8_t sensor_index)
{
    if (sensor_index >= usos_registry_count()) {
        return NULL;
    }
    return &s_comp_health[sensor_index];
}

const usos_system_health_t *usos_health_engine_get_system(void)
{
    return &s_sys_health;
}

const char *usos_health_state_str(usos_health_state_t state)
{
    switch (state) {
        case USOS_HEALTH_HEALTHY:  return "HEALTHY";
        case USOS_HEALTH_DEGRADED: return "DEGRADED";
        case USOS_HEALTH_FAULT:    return "FAULT";
        case USOS_HEALTH_RECOVERY: return "RECOVERY";
        default:                   return "UNKNOWN";
    }
}

uint32_t usos_health_engine_static_ram(void)
{
    return (uint32_t)(sizeof(s_cfg) + sizeof(s_cfg_initialized) +
                      sizeof(s_comp_health) + sizeof(s_sys_health));
}
