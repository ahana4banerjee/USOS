#ifndef USOS_RELIABILITY_H
#define USOS_RELIABILITY_H

#include "usos_reliability_types.h"
#include "usos_health_engine.h"
#include "usos_fault_detector.h"
#include "usos_fault_history.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void usos_reliability_init(void);
void usos_reliability_on_sensor_event(uint8_t sensor_index, uint32_t now_ms);
void usos_reliability_tick(uint32_t now_ms);
uint32_t usos_reliability_static_ram(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_RELIABILITY_H */
