#include "usos_recovery.h"
#include <stddef.h>

usos_recovery_policy_t usos_recovery_default_policy(void)
{
    usos_recovery_policy_t p = {
        .max_retries = (uint8_t)USOS_REC_MAX_RETRIES,
        .cooldown_ms = (uint32_t)USOS_REC_COOLDOWN_MS,
        .window_ms = (uint32_t)USOS_REC_WINDOW_MS,
        .max_recoveries_per_window = (uint8_t)USOS_REC_MAX_PER_WINDOW,
        .max_tier = USOS_REC_TIER_TASK_RESTART,
        .task_restart_safe = false,
        .verify_required_obs = (uint8_t)USOS_REC_VERIFY_OBS,
        .verify_timeout_ms = (uint32_t)USOS_REC_VERIFY_TIMEOUT_MS
    };
    return p;
}

void usos_recovery_budget_prune(usos_recovery_budget_t *b, uint32_t now_ms, uint32_t window_ms)
{
    if (b == NULL || window_ms == 0U) {
        return;
    }

    while (b->count > 0U) {
        uint8_t oldest_idx = (uint8_t)((b->head + USOS_REC_BUDGET_CAP - b->count) % USOS_REC_BUDGET_CAP);
        uint32_t elapsed = (uint32_t)(now_ms - b->timestamps_ms[oldest_idx]); /* Wraparound-safe */
        if (elapsed >= window_ms) {
            b->count--;
        } else {
            break;
        }
    }
}

uint8_t usos_recovery_budget_remaining(usos_recovery_budget_t *b,
                                       const usos_recovery_policy_t *p, uint32_t now_ms)
{
    if (b == NULL || p == NULL) {
        return 0U;
    }
    usos_recovery_budget_prune(b, now_ms, p->window_ms);
    uint8_t cap = (p->max_recoveries_per_window > USOS_REC_BUDGET_CAP)
                      ? (uint8_t)USOS_REC_BUDGET_CAP
                      : p->max_recoveries_per_window;
    return (b->count < cap) ? (uint8_t)(cap - b->count) : 0U;
}

bool usos_recovery_budget_consume(usos_recovery_budget_t *b,
                                  const usos_recovery_policy_t *p, uint32_t now_ms)
{
    if (usos_recovery_budget_remaining(b, p, now_ms) == 0U) {
        return false;
    }
    b->timestamps_ms[b->head] = now_ms;
    b->head = (uint8_t)((b->head + 1U) % USOS_REC_BUDGET_CAP);
    b->count++;
    return true;
}
