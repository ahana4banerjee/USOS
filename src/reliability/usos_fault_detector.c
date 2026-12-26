#include "usos_fault_detector.h"
#include "usos_fault_history.h"
#include "usos_observation.h"
#include "usos_registry.h"
#include "usos_pal_rtos.h"
#include <stddef.h>
#include <string.h>

static usos_fault_thresholds_t s_thresh;
static bool s_thresh_initialized = false;
static uint32_t s_sensor_active_mask[USOS_MAX_SENSORS];
static uint32_t s_sensor_prev_nan[USOS_MAX_SENSORS];
static uint32_t s_sensor_prev_timeout[USOS_MAX_SENSORS];
static uint32_t s_bus_active_mask[USOS_ACTIVE_BUS_COUNT];
static uint32_t s_sys_active_mask = 0U;

usos_fault_thresholds_t usos_fault_default_thresholds(void)
{
    usos_fault_thresholds_t t = {
        .comm_error_threshold = 3U,
        .timeout_threshold = 2U,
        .latency_fault_us = 50000U,
        .missed_sample_threshold = 3U,
        .out_of_range_threshold = 2U,
        .stuck_threshold = 4U,
        .bus_error_threshold = 3U,
        .heap_warn_bytes = 32768U,
        .heap_crit_bytes = 16384U,
        .stack_warn_bytes = 256U,
        .cpu_starvation_permille = 950U
    };
    return t;
}

void usos_fault_detector_init(const usos_fault_thresholds_t *thresholds)
{
    s_thresh = (thresholds != NULL) ? *thresholds : usos_fault_default_thresholds();
    s_thresh_initialized = true;
    memset(s_sensor_active_mask, 0, sizeof(s_sensor_active_mask));
    memset(s_sensor_prev_nan, 0, sizeof(s_sensor_prev_nan));
    memset(s_sensor_prev_timeout, 0, sizeof(s_sensor_prev_timeout));
    memset(s_bus_active_mask, 0, sizeof(s_bus_active_mask));
    s_sys_active_mask = 0U;
}

static void latch_fault(uint32_t *mask, usos_fault_type_t type, bool active,
                        uint32_t now_ms, uint8_t comp_id, usos_obs_domain_t domain,
                        usos_fault_severity_t sev, int32_t status, uint32_t ctx)
{
    uint32_t bit = (1UL << (uint32_t)type);
    if (!active) {
        *mask &= ~bit;
        return;
    }
    if ((*mask & bit) != 0U) {
        return; /* Deduplicate while fault remains continuously active */
    }
    *mask |= bit;

    usos_fault_event_t ev = {
        .timestamp_ms = now_ms,
        .component_id = comp_id,
        .domain = (uint8_t)domain,
        .fault_type = (uint8_t)type,
        .severity = (uint8_t)sev,
        .status_code = status,
        .context_value = ctx
    };
    usos_fault_history_push(&ev);

#if USOS_OBS_LOG_SUMMARY
    usos_pal_log("USOS_FLT", "comp=%u fault=%s sev=%u ctx=%lu",
                 (unsigned)comp_id, usos_fault_type_str(type),
                 (unsigned)sev, (unsigned long)ctx);
#endif
}

bool usos_fault_detector_eval_sensor(uint8_t sensor_index, uint32_t now_ms)
{
    if (!s_thresh_initialized) {
        usos_fault_detector_init(NULL);
    }
    if (sensor_index >= usos_registry_count()) {
        return false;
    }

    const usos_sensor_stats_t *st = usos_observation_get_sensor(sensor_index);
    if (st == NULL) {
        return false;
    }

    uint32_t *mask = &s_sensor_active_mask[sensor_index];

    bool comm_fail = (st->consecutive_errors >= s_thresh.comm_error_threshold);
    latch_fault(mask, USOS_FAULT_COMM_FAILURE, comm_fail, now_ms, sensor_index,
                USOS_OBS_SENSOR, USOS_SEV_CRITICAL, -1, st->consecutive_errors);

    bool new_timeout = (st->timeout_count > s_sensor_prev_timeout[sensor_index]);
    s_sensor_prev_timeout[sensor_index] = st->timeout_count;
    bool timeout_fault = (st->consecutive_errors > 0U) &&
                         (st->timeout_count >= s_thresh.timeout_threshold || new_timeout);
    latch_fault(mask, USOS_FAULT_TIMEOUT,
                (st->consecutive_errors > 0U) && (st->timeout_count >= s_thresh.timeout_threshold),
                now_ms, sensor_index, USOS_OBS_SENSOR, USOS_SEV_ERROR, -2, st->timeout_count);
    (void)timeout_fault;

    bool lat_fault = (st->avg_latency_us > s_thresh.latency_fault_us);
    latch_fault(mask, USOS_FAULT_EXCESSIVE_LATENCY, lat_fault, now_ms, sensor_index,
                USOS_OBS_SENSOR, USOS_SEV_WARNING, 0, st->avg_latency_us);

    bool missed_fault = (st->missed_samples >= s_thresh.missed_sample_threshold);
    latch_fault(mask, USOS_FAULT_MISSED_SAMPLES, missed_fault, now_ms, sensor_index,
                USOS_OBS_SENSOR, USOS_SEV_WARNING, 0, st->missed_samples);

    bool nan_active = (st->nan_count > s_sensor_prev_nan[sensor_index]);
    s_sensor_prev_nan[sensor_index] = st->nan_count;
    if (nan_active) {
        latch_fault(mask, USOS_FAULT_NAN_VALUE, true, now_ms, sensor_index,
                    USOS_OBS_SENSOR, USOS_SEV_ERROR, 0, st->nan_count);
    } else if (st->consecutive_errors == 0U && st->has_reading) {
        *mask &= ~(1UL << (uint32_t)USOS_FAULT_NAN_VALUE);
    }

    bool oor_fault = (st->out_of_range_count >= s_thresh.out_of_range_threshold) &&
                     (st->consecutive_errors == 0U);
    latch_fault(mask, USOS_FAULT_OUT_OF_RANGE, oor_fault, now_ms, sensor_index,
                USOS_OBS_SENSOR, USOS_SEV_ERROR, 0, st->out_of_range_count);

    bool stuck_fault = (st->stuck_count >= s_thresh.stuck_threshold);
    latch_fault(mask, USOS_FAULT_STUCK_VALUE, stuck_fault, now_ms, sensor_index,
                USOS_OBS_SENSOR, USOS_SEV_WARNING, 0, st->stuck_count);

    return comm_fail;
}

void usos_fault_detector_eval_bus(usos_bus_type_t bus, uint32_t now_ms)
{
    if (!s_thresh_initialized) {
        usos_fault_detector_init(NULL);
    }
    if (bus == USOS_BUS_NONE || (uint8_t)bus > USOS_ACTIVE_BUS_COUNT) {
        return;
    }

    const usos_hw_bus_stats_t *bst = usos_observation_get_bus(bus);
    if (bst == NULL) {
        return;
    }

    uint32_t *mask = &s_bus_active_mask[(uint8_t)bus - 1U];
    uint8_t bus_id = (uint8_t)(0x80U | (uint8_t)bus);

    bool nack_fault = (bst->consecutive_errors >= s_thresh.bus_error_threshold) ||
                      (bst->nack_or_timeout_count >= s_thresh.bus_error_threshold &&
                       bst->consecutive_errors > 0U);
    latch_fault(mask, USOS_FAULT_BUS_NACK, nack_fault, now_ms, bus_id,
                USOS_OBS_HARDWARE, USOS_SEV_ERROR, bst->last_error_code,
                bst->nack_or_timeout_count);

    latch_fault(mask, USOS_FAULT_BUS_UNAVAILABLE, !bst->available, now_ms, bus_id,
                USOS_OBS_HARDWARE, USOS_SEV_CRITICAL, bst->last_error_code,
                bst->consecutive_errors);
}

void usos_fault_detector_eval_runtime(uint32_t now_ms)
{
    if (!s_thresh_initialized) {
        usos_fault_detector_init(NULL);
    }
    const usos_runtime_stats_t *rt = usos_observation_get_runtime();
    if (rt == NULL || rt->timestamp_ms == 0U) {
        return;
    }

    bool low_heap_crit = (rt->free_heap_bytes > 0U && rt->free_heap_bytes < s_thresh.heap_crit_bytes);
    bool low_heap_warn = (rt->free_heap_bytes > 0U && rt->free_heap_bytes < s_thresh.heap_warn_bytes);
    latch_fault(&s_sys_active_mask, USOS_FAULT_LOW_HEAP, low_heap_warn || low_heap_crit,
                now_ms, USOS_SYSTEM_COMPONENT_ID, USOS_OBS_RUNTIME,
                low_heap_crit ? USOS_SEV_CRITICAL : USOS_SEV_WARNING,
                0, rt->free_heap_bytes);

    uint32_t min_stack = 0xFFFFFFFFU;
    bool stack_low = false;
    for (uint8_t i = 0U; i < rt->tracked_count; ++i) {
        uint32_t hwm = rt->tasks[i].stack_hwm_bytes;
        if (hwm > 0U && hwm < s_thresh.stack_warn_bytes) {
            stack_low = true;
            if (hwm < min_stack) {
                min_stack = hwm;
            }
        }
    }
    latch_fault(&s_sys_active_mask, USOS_FAULT_STACK_PRESSURE, stack_low,
                now_ms, USOS_SYSTEM_COMPONENT_ID, USOS_OBS_RUNTIME,
                USOS_SEV_ERROR, 0, stack_low ? min_stack : 0U);

    bool starved = (rt->total_cpu_permille != 0xFFFFU &&
                    rt->total_cpu_permille >= s_thresh.cpu_starvation_permille);
    latch_fault(&s_sys_active_mask, USOS_FAULT_TASK_STARVATION, starved,
                now_ms, USOS_SYSTEM_COMPONENT_ID, USOS_OBS_RUNTIME,
                USOS_SEV_ERROR, 0, rt->total_cpu_permille);

    latch_fault(&s_sys_active_mask, USOS_FAULT_WATCHDOG,
                (rt->wdt_status != 0 && rt->wdt_status != -2),
                now_ms, USOS_SYSTEM_COMPONENT_ID, USOS_OBS_RUNTIME,
                USOS_SEV_CRITICAL, rt->wdt_status, (uint32_t)rt->wdt_status);
}

uint32_t usos_fault_detector_active_mask(uint8_t sensor_index)
{
    if (sensor_index >= USOS_MAX_SENSORS) {
        return 0U;
    }
    return s_sensor_active_mask[sensor_index];
}

const char *usos_fault_type_str(usos_fault_type_t fault_type)
{
    switch (fault_type) {
        case USOS_FAULT_NONE:              return "NONE";
        case USOS_FAULT_COMM_FAILURE:      return "COMM_FAILURE";
        case USOS_FAULT_BUS_NACK:          return "BUS_NACK";
        case USOS_FAULT_TIMEOUT:           return "TIMEOUT";
        case USOS_FAULT_EXCESSIVE_LATENCY: return "EXCESSIVE_LATENCY";
        case USOS_FAULT_MISSED_SAMPLES:    return "MISSED_SAMPLES";
        case USOS_FAULT_NAN_VALUE:         return "NAN_VALUE";
        case USOS_FAULT_OUT_OF_RANGE:      return "OUT_OF_RANGE";
        case USOS_FAULT_STUCK_VALUE:       return "STUCK_VALUE";
        case USOS_FAULT_BUS_UNAVAILABLE:   return "BUS_UNAVAILABLE";
        case USOS_FAULT_TASK_STARVATION:   return "TASK_STARVATION";
        case USOS_FAULT_LOW_HEAP:          return "LOW_HEAP";
        case USOS_FAULT_STACK_PRESSURE:    return "STACK_PRESSURE";
        case USOS_FAULT_WATCHDOG:           return "WATCHDOG";
        case USOS_FAULT_COMPONENT_ISOLATED: return "COMPONENT_ISOLATED";
        default:                            return "UNKNOWN";
    }
}

uint32_t usos_fault_detector_static_ram(void)
{
    return (uint32_t)(sizeof(s_thresh) + sizeof(s_thresh_initialized) +
                      sizeof(s_sensor_active_mask) +
                      sizeof(s_sensor_prev_nan) + sizeof(s_sensor_prev_timeout) +
                      sizeof(s_bus_active_mask) + sizeof(s_sys_active_mask));
}
