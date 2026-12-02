#ifndef USOS_RELIABILITY_TYPES_H
#define USOS_RELIABILITY_TYPES_H

#include "usos_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USOS_SYSTEM_COMPONENT_ID 0xFFU

/**
 * @brief Transparent factor breakdown (0..100 each) backing every health score.
 */
typedef struct {
    uint8_t comm_success_score;
    uint8_t latency_score;
    uint8_t freshness_score;
    uint8_t validity_score;
    uint8_t runtime_score;
    uint8_t memory_score;
} usos_health_factors_t;

/**
 * @brief Configurable weights (must sum to 100) and hysteresis thresholds.
 */
typedef struct {
    uint8_t weight_comm;
    uint8_t weight_validity;
    uint8_t weight_latency;
    uint8_t weight_freshness;
    uint8_t weight_runtime;
    uint8_t weight_memory;

    uint8_t healthy_to_degraded_score;     /**< Drop below this -> DEGRADED */
    uint8_t degraded_to_healthy_score;     /**< Rise to/above this -> HEALTHY (hysteresis) */
    uint8_t degraded_to_fault_score;       /**< Drop below this -> FAULT */

    uint8_t consecutive_bad_for_degraded;
    uint8_t consecutive_bad_for_fault;
    uint8_t consecutive_good_for_healthy;

    uint32_t latency_warn_us;
    uint32_t latency_fault_us;
    uint32_t heap_warn_bytes;
    uint32_t heap_crit_bytes;
    uint32_t stack_warn_bytes;
} usos_health_config_t;

/**
 * @brief Per-component health state, score, factors, and hysteresis counters.
 */
typedef struct {
    usos_health_state_t state;
    uint8_t score;
    usos_health_factors_t factors;
    uint8_t bad_streak;
    uint8_t good_streak;
    bool critical_fault_active;
} usos_component_health_t;

/**
 * @brief System-wide health summary across all components + runtime/memory.
 */
typedef struct {
    usos_health_state_t state;
    uint8_t score;
    usos_health_factors_t factors;
    uint8_t degraded_components;
    uint8_t faulted_components;
} usos_system_health_t;

typedef enum {
    USOS_FAULT_NONE = 0,
    USOS_FAULT_COMM_FAILURE,
    USOS_FAULT_BUS_NACK,
    USOS_FAULT_TIMEOUT,
    USOS_FAULT_EXCESSIVE_LATENCY,
    USOS_FAULT_MISSED_SAMPLES,
    USOS_FAULT_NAN_VALUE,
    USOS_FAULT_OUT_OF_RANGE,
    USOS_FAULT_STUCK_VALUE,
    USOS_FAULT_BUS_UNAVAILABLE,
    USOS_FAULT_TASK_STARVATION,
    USOS_FAULT_LOW_HEAP,
    USOS_FAULT_STACK_PRESSURE,
    USOS_FAULT_WATCHDOG,
    USOS_FAULT_COMPONENT_ISOLATED
} usos_fault_type_t;

typedef enum {
    USOS_SEV_INFO = 0,
    USOS_SEV_WARNING,
    USOS_SEV_ERROR,
    USOS_SEV_CRITICAL
} usos_fault_severity_t;

/**
 * @brief Classified fault record stored in the bounded Fault History Ring Buffer.
 */
typedef struct {
    uint32_t timestamp_ms;
    uint8_t component_id;          /**< Sensor index, bus ID, or USOS_SYSTEM_COMPONENT_ID */
    uint8_t domain;                /**< usos_obs_domain_t */
    uint8_t fault_type;            /**< usos_fault_type_t */
    uint8_t severity;              /**< usos_fault_severity_t */
    int32_t status_code;
    uint32_t context_value;        /**< Relevant count/bytes/latency context */
} usos_fault_event_t;

/**
 * @brief Configurable deterministic fault detection thresholds.
 */
typedef struct {
    uint32_t comm_error_threshold;
    uint32_t timeout_threshold;
    uint32_t latency_fault_us;
    uint32_t missed_sample_threshold;
    uint32_t out_of_range_threshold;
    uint32_t stuck_threshold;
    uint32_t bus_error_threshold;
    uint32_t heap_warn_bytes;
    uint32_t heap_crit_bytes;
    uint32_t stack_warn_bytes;
    uint16_t cpu_starvation_permille;
} usos_fault_thresholds_t;

#ifdef __cplusplus
}
#endif

#endif /* USOS_RELIABILITY_TYPES_H */
