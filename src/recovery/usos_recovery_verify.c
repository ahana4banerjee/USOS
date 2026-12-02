#include "usos_recovery.h"
#include "usos_observation.h"
#include "usos_fault_detector.h"
#include <stddef.h>

void usos_recovery_verify_begin(usos_recovery_verify_t *v, uint8_t sensor_index, uint32_t now_ms)
{
    if (v == NULL) {
        return;
    }
    const usos_sensor_stats_t *st = usos_observation_get_sensor(sensor_index);
    v->active = true;
    v->start_ms = now_ms;
    v->good_obs_count = 0U;
    v->baseline_last_read_ms = (st != NULL) ? st->last_read_ms : now_ms;
    v->baseline_success_reads = (st != NULL) ? st->success_reads : 0U;
}

int usos_recovery_verify_step(usos_recovery_verify_t *v, uint8_t sensor_index,
                              const usos_recovery_policy_t *p, uint32_t now_ms)
{
    if (v == NULL || p == NULL || !v->active) {
        return -1;
    }

    const usos_sensor_stats_t *st = usos_observation_get_sensor(sensor_index);
    if (st == NULL) {
        return -1;
    }

    /* Check for new observation since baseline */
    bool has_new_success = (st->success_reads > v->baseline_success_reads) &&
                           (st->last_read_ms != v->baseline_last_read_ms || st->success_reads > v->baseline_success_reads);

    if (st->last_read_ms != v->baseline_last_read_ms && st->consecutive_errors > 0U) {
        v->active = false;
        return -1; /* New communication error during verification */
    }

    if (has_new_success) {
        v->baseline_success_reads = st->success_reads;
        v->baseline_last_read_ms = st->last_read_ms;

        if (st->recent_nan_count > 0U || st->recent_oor_count > 0U ||
            st->consecutive_errors > 0U) {
            v->active = false;
            return -1; /* Invalid reading during verification */
        }

        v->good_obs_count++;
        if (v->good_obs_count >= p->verify_required_obs) {
            v->active = false;
            return 1; /* Verification PASSED */
        }
    }

    if ((uint32_t)(now_ms - v->start_ms) >= p->verify_timeout_ms) {
        v->active = false;
        return -1; /* Verification TIMEOUT */
    }

    return 0; /* Still verifying */
}
