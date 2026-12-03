#ifndef USOS_ADAPTIVE_TYPES_H
#define USOS_ADAPTIVE_TYPES_H

#include "usos_types.h"
#include "usos_reliability_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    USOS_ADAPT_MODE_NORMAL = 0,
    USOS_ADAPT_MODE_STABLE,
    USOS_ADAPT_MODE_HIGH_ACTIVITY,
    USOS_ADAPT_MODE_DIAGNOSTIC,
    USOS_ADAPT_MODE_RESOURCE_CONSTRAINED,
    USOS_ADAPT_MODE_FIXED
} usos_adaptive_mode_t;

typedef enum {
    USOS_ADAPT_ROC_STABLE = 0,
    USOS_ADAPT_ROC_MODERATE,
    USOS_ADAPT_ROC_RAPID
} usos_adaptive_roc_class_t;

typedef enum {
    USOS_ADAPT_RES_NORMAL = 0,
    USOS_ADAPT_RES_CPU_HIGH,
    USOS_ADAPT_RES_HEAP_LOW,
    USOS_ADAPT_RES_CRITICAL
} usos_adaptive_resource_class_t;

typedef enum {
    USOS_ADAPT_REASON_INIT = 0,
    USOS_ADAPT_REASON_FIXED_RATE,
    USOS_ADAPT_REASON_STABLE_SIGNAL,
    USOS_ADAPT_REASON_MODERATE_CHANGE,
    USOS_ADAPT_REASON_RAPID_CHANGE,
    USOS_ADAPT_REASON_DEGRADED_HEALTH,
    USOS_ADAPT_REASON_FAULT_DIAGNOSTIC,
    USOS_ADAPT_REASON_RECENT_FAULTS,
    USOS_ADAPT_REASON_RECOVERY_RESTORE,
    USOS_ADAPT_REASON_CPU_PRESSURE,
    USOS_ADAPT_REASON_HEAP_PRESSURE
} usos_adaptive_reason_t;

/**
 * @brief Configurable Adaptive Sampling Policy parameters (integer-friendly).
 */
typedef struct {
    uint32_t decision_period_ms;      /**< Minimum time between normal policy evaluations */
    uint32_t roc_moderate_milli_per_s;/**< |dx/dt| * 1000 threshold for moderate change */
    uint32_t roc_rapid_milli_per_s;   /**< |dx/dt| * 1000 threshold for rapid change */
    uint8_t step_up_pct;              /**< % increase per stable step (e.g. 25 = +25%) */
    uint8_t step_down_pct;            /**< % decrease per rapid/degraded step (e.g. 50 = -50%) */
    uint8_t stable_streak_required;   /**< Consecutive stable decisions before backing off */
    uint8_t rapid_streak_required;    /**< Consecutive rapid decisions before stepping down */
    uint8_t recovery_hold_ticks;      /**< Conservative ticks in RECOVERY before restoring */
    uint32_t fault_window_ms;         /**< Lookback window in fault history for recent faults */
    uint8_t fault_burst_threshold;    /**< Recent faults in window to trigger diagnostic mode */
    uint16_t cpu_high_permille;       /**< CPU permille threshold for throttling */
    uint32_t heap_low_bytes;          /**< Free heap threshold for resource throttling */
} usos_adaptive_policy_config_t;

/**
 * @brief Per-sensor runtime adaptive state.
 */
typedef struct {
    usos_adaptive_mode_t mode;
    usos_adaptive_reason_t last_reason;
    usos_adaptive_roc_class_t roc_class;
    usos_adaptive_resource_class_t res_class;
    uint32_t current_interval_ms;
    uint32_t last_decision_ms;
    uint32_t last_seen_fault_total;
    uint32_t last_seen_reads;
    uint8_t stable_streak;
    uint8_t rapid_streak;
    uint8_t recovery_ticks;
    uint32_t adaptation_count;
} usos_adaptive_sensor_state_t;

/**
 * @brief Fixed-size adaptation trace event suitable for Stage 7 MQTT telemetry.
 */
typedef struct {
    uint32_t timestamp_ms;
    uint8_t sensor_index;
    uint8_t prev_mode;
    uint8_t new_mode;
    uint8_t health_state;
    uint8_t roc_class;
    uint8_t res_class;
    uint8_t reason;
    uint8_t reserved;
    uint32_t old_interval_ms;
    uint32_t new_interval_ms;
} usos_adaptive_trace_event_t;

#ifdef __cplusplus
}
#endif

#endif /* USOS_ADAPTIVE_TYPES_H */
