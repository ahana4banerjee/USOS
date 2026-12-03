#ifndef USOS_ADAPTIVE_INTERNAL_H
#define USOS_ADAPTIVE_INTERNAL_H

#include "usos_adaptive.h"
#include "usos_registry.h"

typedef struct {
    uint32_t new_interval_ms;
    usos_adaptive_mode_t new_mode;
    usos_adaptive_reason_t reason;
    usos_adaptive_roc_class_t roc_class;
    usos_adaptive_resource_class_t res_class;
} usos_adaptive_decision_t;

void usos_adaptive_resolve_bounds(const usos_sensor_config_t *cfg,
                                  uint32_t *out_min_ms,
                                  uint32_t *out_max_ms,
                                  uint32_t *out_required_ms);

usos_adaptive_decision_t usos_adaptive_policy_evaluate(
    uint8_t sensor_index,
    const usos_sensor_config_t *cfg,
    usos_adaptive_sensor_state_t *st,
    const usos_adaptive_policy_config_t *policy,
    uint32_t now_ms);

#endif /* USOS_ADAPTIVE_INTERNAL_H */
