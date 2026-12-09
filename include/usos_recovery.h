#ifndef USOS_RECOVERY_H
#define USOS_RECOVERY_H

#include "usos_recovery_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*usos_recovery_retry_fn_t)(float *out_val, void *ctx);

/**
 * @brief Optional non-blocking callback invoked on recovery state/action transitions.
 */
typedef void (*usos_recovery_event_cb_t)(uint8_t sensor_index,
                                         const usos_recovery_ctx_t *ctx,
                                         const char *result_str,
                                         uint32_t now_ms);

void usos_recovery_set_event_cb(usos_recovery_event_cb_t cb);

usos_recovery_policy_t usos_recovery_default_policy(void);
void usos_recovery_init(void);
void usos_recovery_set_policy(uint8_t sensor_index, const usos_recovery_policy_t *policy);

/**
 * @brief Bind a driver read function for the RETRY recovery tier.
 */
void usos_recovery_bind_retry_fn(uint8_t sensor_index, usos_recovery_retry_fn_t fn, void *ctx);

/**
 * @brief Notify Recovery Engine of an active eligible fault on a sensor component.
 * Deduplicates repeated notifications if recovery or isolation is already active.
 */
void usos_recovery_on_fault(uint8_t sensor_index, usos_fault_type_t fault_type, uint32_t now_ms);

/**
 * @brief Periodic/event tick driving recovery execution, cooldowns, and verification.
 */
void usos_recovery_tick(uint32_t now_ms);

bool usos_recovery_is_isolated(uint8_t sensor_index);
bool usos_recovery_is_fault_recoverable(usos_fault_type_t fault_type);
const usos_recovery_ctx_t *usos_recovery_get_ctx(uint8_t sensor_index);
const char *usos_recovery_state_str(usos_recovery_state_t state);
const char *usos_recovery_tier_str(usos_recovery_tier_t tier);
uint32_t usos_recovery_static_ram(void);

/* Internal sub-module APIs (policy & verification) */
void usos_recovery_budget_prune(usos_recovery_budget_t *b, uint32_t now_ms, uint32_t window_ms);
uint8_t usos_recovery_budget_remaining(usos_recovery_budget_t *b,
                                       const usos_recovery_policy_t *p, uint32_t now_ms);
bool usos_recovery_budget_consume(usos_recovery_budget_t *b,
                                  const usos_recovery_policy_t *p, uint32_t now_ms);

void usos_recovery_verify_begin(usos_recovery_verify_t *v, uint8_t sensor_index, uint32_t now_ms);
int usos_recovery_verify_step(usos_recovery_verify_t *v, uint8_t sensor_index,
                              const usos_recovery_policy_t *p, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* USOS_RECOVERY_H */
