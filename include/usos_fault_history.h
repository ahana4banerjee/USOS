#ifndef USOS_FAULT_HISTORY_H
#define USOS_FAULT_HISTORY_H

#include "usos_reliability_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void usos_fault_history_init(void);
void usos_fault_history_push(const usos_fault_event_t *event);
uint32_t usos_fault_history_count(void);
uint32_t usos_fault_history_total_recorded(void);
uint32_t usos_fault_history_overwrites(void);

/**
 * @brief Retrieve fault event in chronological order (0 = oldest retained).
 * @return true on success, false if index >= count or out_event == NULL.
 */
bool usos_fault_history_get(uint32_t chronological_idx, usos_fault_event_t *out_event);
uint32_t usos_fault_history_static_ram(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_FAULT_HISTORY_H */
