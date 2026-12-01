#ifndef USOS_FAULT_DETECTOR_H
#define USOS_FAULT_DETECTOR_H

#include "usos_reliability_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

usos_fault_thresholds_t usos_fault_default_thresholds(void);
void usos_fault_detector_init(const usos_fault_thresholds_t *thresholds);

/**
 * @brief Evaluate sensor observations for faults; returns true if a critical fault is active.
 */
bool usos_fault_detector_eval_sensor(uint8_t sensor_index, uint32_t now_ms);

/**
 * @brief Evaluate hardware bus observations for faults.
 */
void usos_fault_detector_eval_bus(usos_bus_type_t bus, uint32_t now_ms);

/**
 * @brief Evaluate FreeRTOS runtime, heap, stack, and watchdog observations for faults.
 */
void usos_fault_detector_eval_runtime(uint32_t now_ms);

uint32_t usos_fault_detector_active_mask(uint8_t sensor_index);
const char *usos_fault_type_str(usos_fault_type_t fault_type);
uint32_t usos_fault_detector_static_ram(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_FAULT_DETECTOR_H */
