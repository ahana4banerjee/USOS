#ifndef USOS_HEALTH_ENGINE_H
#define USOS_HEALTH_ENGINE_H

#include "usos_reliability_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

usos_health_config_t usos_health_default_config(void);
void usos_health_engine_init(const usos_health_config_t *cfg);
void usos_health_engine_set_config(const usos_health_config_t *cfg);

/**
 * @brief Evaluate a single sensor component's health score, factors, and state.
 */
void usos_health_engine_eval_sensor(uint8_t sensor_index, bool critical_fault);

/**
 * @brief Recompute overall system health across all sensors, runtime, and memory.
 */
void usos_health_engine_eval_system(void);

/**
 * @brief Stage 5 integration hooks for RECOVERY state transitions.
 */
void usos_health_engine_enter_recovery(uint8_t sensor_index);
void usos_health_engine_notify_recovery_result(uint8_t sensor_index, bool success);

const usos_component_health_t *usos_health_engine_get_component(uint8_t sensor_index);
const usos_system_health_t *usos_health_engine_get_system(void);
const char *usos_health_state_str(usos_health_state_t state);
uint32_t usos_health_engine_static_ram(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_HEALTH_ENGINE_H */
