#ifndef USOS_RECOVERY_TYPES_H
#define USOS_RECOVERY_TYPES_H

#include "usos_types.h"
#include "usos_reliability_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USOS_REC_BUDGET_CAP 16U

typedef enum {
    USOS_REC_TIER_NONE = 0,
    USOS_REC_TIER_RETRY,
    USOS_REC_TIER_REINIT_DRIVER,
    USOS_REC_TIER_RESET_HW,
    USOS_REC_TIER_TASK_RESTART,
    USOS_REC_TIER_ISOLATED
} usos_recovery_tier_t;

typedef enum {
    USOS_REC_STATE_IDLE = 0,
    USOS_REC_STATE_EXECUTING,
    USOS_REC_STATE_VERIFYING,
    USOS_REC_STATE_COOLDOWN,
    USOS_REC_STATE_ISOLATED
} usos_recovery_state_t;

/**
 * @brief Per-component configurable recovery policy.
 */
typedef struct {
    uint8_t max_retries;
    uint32_t cooldown_ms;
    uint32_t window_ms;
    uint8_t max_recoveries_per_window;
    usos_recovery_tier_t max_tier;
    bool task_restart_safe;
    uint8_t verify_required_obs;
    uint32_t verify_timeout_ms;
} usos_recovery_policy_t;

/**
 * @brief Static sliding-window recovery budget tracker.
 */
typedef struct {
    uint32_t timestamps_ms[USOS_REC_BUDGET_CAP];
    uint8_t head;
    uint8_t count;
} usos_recovery_budget_t;

/**
 * @brief Post-recovery verification context.
 */
typedef struct {
    bool active;
    uint32_t start_ms;
    uint32_t baseline_last_read_ms;
    uint32_t baseline_success_reads;
    uint8_t good_obs_count;
} usos_recovery_verify_t;

/**
 * @brief Per-component recovery state machine context.
 */
typedef struct {
    usos_recovery_state_t state;
    usos_recovery_tier_t current_tier;
    usos_fault_type_t trigger_fault;
    uint8_t retry_attempt;
    uint32_t last_action_ms;
    uint32_t total_attempts;
    uint32_t total_successes;
    bool isolated;
    bool in_progress;
    usos_recovery_budget_t budget;
    usos_recovery_verify_t verify;
} usos_recovery_ctx_t;

#ifdef __cplusplus
}
#endif

#endif /* USOS_RECOVERY_TYPES_H */
