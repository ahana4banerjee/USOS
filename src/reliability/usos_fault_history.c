#include "usos_fault_history.h"
#include <stddef.h>
#include <string.h>

static usos_fault_event_t s_ring[USOS_FAULT_HISTORY_SIZE];
static uint32_t s_write_idx = 0U;
static uint32_t s_count = 0U;
static uint32_t s_total_recorded = 0U;
static uint32_t s_overwrites = 0U;

void usos_fault_history_init(void)
{
    memset(s_ring, 0, sizeof(s_ring));
    s_write_idx = 0U;
    s_count = 0U;
    s_total_recorded = 0U;
    s_overwrites = 0U;
}

void usos_fault_history_push(const usos_fault_event_t *event)
{
    if (event == NULL) {
        return;
    }

    s_ring[s_write_idx] = *event;
    s_write_idx = (s_write_idx + 1U) % (uint32_t)USOS_FAULT_HISTORY_SIZE;
    s_total_recorded++;

    if (s_count < (uint32_t)USOS_FAULT_HISTORY_SIZE) {
        s_count++;
    } else {
        s_overwrites++;
    }
}

uint32_t usos_fault_history_count(void)
{
    return s_count;
}

uint32_t usos_fault_history_total_recorded(void)
{
    return s_total_recorded;
}

uint32_t usos_fault_history_overwrites(void)
{
    return s_overwrites;
}

bool usos_fault_history_get(uint32_t chronological_idx, usos_fault_event_t *out_event)
{
    if (out_event == NULL || chronological_idx >= s_count) {
        return false;
    }

    uint32_t start = (s_count < (uint32_t)USOS_FAULT_HISTORY_SIZE) ? 0U : s_write_idx;
    uint32_t idx = (start + chronological_idx) % (uint32_t)USOS_FAULT_HISTORY_SIZE;
    *out_event = s_ring[idx];
    return true;
}

uint32_t usos_fault_history_static_ram(void)
{
    return (uint32_t)(sizeof(s_ring) + sizeof(s_write_idx) + sizeof(s_count) +
                      sizeof(s_total_recorded) + sizeof(s_overwrites));
}
