#ifndef USOS_ADAPTIVE_H
#define USOS_ADAPTIVE_H

#include "usos_adaptive_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Return default adaptive sampling policy configuration.
 */
usos_adaptive_policy_config_t usos_adaptive_default_policy(void);

/**
 * @brief Initialize the Adaptive Sampling Engine and trace ring buffer.
 */
void usos_adaptive_init(const usos_adaptive_policy_config_t *policy);

/**
 * @brief Override adaptive policy configuration at runtime.
 */
void usos_adaptive_set_policy(const usos_adaptive_policy_config_t *policy);

/**
 * @brief Evaluate immediate adaptive response on a sensor observation event.
 * Reacts immediately to FAULT / DEGRADED / RECOVERY transitions without waiting
 * for the periodic tick, while respecting hysteresis for normal fluctuations.
 */
void usos_adaptive_on_sensor_event(uint8_t sensor_index, uint32_t now_ms);

/**
 * @brief Periodic adaptive policy tick across all registered sensors.
 */
void usos_adaptive_tick(uint32_t now_ms);

/**
 * @brief Get read-only adaptive state for a sensor, or NULL if out of bounds.
 */
const usos_adaptive_sensor_state_t *usos_adaptive_get_sensor(uint8_t sensor_index);

/**
 * @brief Get current enforced sampling interval (ms) for a sensor.
 */
uint32_t usos_adaptive_get_interval_ms(uint8_t sensor_index);

/**
 * @brief Number of retained adaptation trace events in the static ring buffer.
 */
uint32_t usos_adaptive_trace_count(void);

/**
 * @brief Total adaptation events recorded since boot (including overwritten).
 */
uint32_t usos_adaptive_trace_total(void);

/**
 * @brief Retrieve adaptation trace event in chronological order (0 = oldest retained).
 */
bool usos_adaptive_trace_get(uint32_t chronological_idx,
                             usos_adaptive_trace_event_t *out_event);

const char *usos_adaptive_mode_str(usos_adaptive_mode_t mode);
const char *usos_adaptive_reason_str(usos_adaptive_reason_t reason);

/**
 * @brief Static RAM bytes owned by the Adaptive Engine.
 */
uint32_t usos_adaptive_static_ram(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_ADAPTIVE_H */
