#include "usos_telemetry_internal.h"
#include "usos_pal_rtos.h"
#include <string.h>

static usos_pal_mutex_t s_q_mutex = USOS_PAL_MUTEX_INVALID;
static void q_lock(void) { usos_pal_mutex_lock(s_q_mutex); }
static void q_unlock(void) { usos_pal_mutex_unlock(s_q_mutex); }

static usos_tel_event_t s_ring[USOS_TEL_QUEUE_LEN];
static uint32_t s_head = 0U;
static uint32_t s_count = 0U;
static uint32_t s_seq_counter = 0U;
static uint32_t s_high_water = 0U;
static uint32_t s_enqueued = 0U;
static uint32_t s_periodic_coalesced = 0U;
static uint32_t s_periodic_dropped = 0U;
static uint32_t s_critical_dropped = 0U;

void usos_tel_queue_init(void)
{
    if (s_q_mutex == USOS_PAL_MUTEX_INVALID) {
        (void)usos_pal_mutex_create(&s_q_mutex);
    }
    q_lock();
    memset(s_ring, 0, sizeof(s_ring));
    s_head = 0U;
    s_count = 0U;
    s_seq_counter = 0U;
    s_high_water = 0U;
    s_enqueued = 0U;
    s_periodic_coalesced = 0U;
    s_periodic_dropped = 0U;
    s_critical_dropped = 0U;
    q_unlock();
}

static void remove_at_offset(uint32_t offset)
{
    for (uint32_t i = offset; i + 1U < s_count; ++i) {
        uint32_t dst = (s_head + i) % USOS_TEL_QUEUE_LEN;
        uint32_t src = (s_head + i + 1U) % USOS_TEL_QUEUE_LEN;
        s_ring[dst] = s_ring[src];
    }
    s_count--;
}

bool usos_tel_queue_push(const usos_tel_event_t *ev)
{
    if (ev == NULL) {
        return false;
    }

    q_lock();

    /* Coalesce matching periodic snapshot in-place to keep queue fresh */
    if (ev->priority == (uint8_t)USOS_TEL_PRIO_PERIODIC) {
        for (uint32_t i = 0U; i < s_count; ++i) {
            uint32_t idx = (s_head + i) % USOS_TEL_QUEUE_LEN;
            if (s_ring[idx].priority == (uint8_t)USOS_TEL_PRIO_PERIODIC &&
                s_ring[idx].type == ev->type &&
                s_ring[idx].component_id == ev->component_id) {
                usos_tel_event_t copy = *ev;
                copy.seq = ++s_seq_counter;
                s_ring[idx] = copy;
                s_periodic_coalesced++;
                s_enqueued++;
                q_unlock();
                return true;
            }
        }
    }

    /* If full, evict the oldest periodic event to preserve critical events */
    if (s_count >= (uint32_t)USOS_TEL_QUEUE_LEN) {
        bool evicted = false;
        for (uint32_t i = 0U; i < s_count; ++i) {
            uint32_t idx = (s_head + i) % USOS_TEL_QUEUE_LEN;
            if (s_ring[idx].priority == (uint8_t)USOS_TEL_PRIO_PERIODIC) {
                remove_at_offset(i);
                s_periodic_dropped++;
                evicted = true;
                break;
            }
        }
        if (!evicted) {
            if (ev->priority == (uint8_t)USOS_TEL_PRIO_CRITICAL) {
                s_critical_dropped++;
            } else {
                s_periodic_dropped++;
            }
            q_unlock();
            return false;
        }
    }

    uint32_t tail = (s_head + s_count) % USOS_TEL_QUEUE_LEN;
    s_ring[tail] = *ev;
    s_ring[tail].seq = ++s_seq_counter;
    s_count++;
    s_enqueued++;
    if (s_count > s_high_water) {
        s_high_water = s_count;
    }

    q_unlock();
    return true;
}

bool usos_tel_queue_peek(usos_tel_event_t *out_ev)
{
    if (out_ev == NULL) {
        return false;
    }
    q_lock();
    if (s_count == 0U) {
        q_unlock();
        return false;
    }
    *out_ev = s_ring[s_head];
    q_unlock();
    return true;
}

bool usos_tel_queue_pop(usos_tel_event_t *out_ev)
{
    if (out_ev == NULL) {
        return false;
    }
    q_lock();
    if (s_count == 0U) {
        q_unlock();
        return false;
    }
    *out_ev = s_ring[s_head];
    s_head = (s_head + 1U) % USOS_TEL_QUEUE_LEN;
    s_count--;
    q_unlock();
    return true;
}

bool usos_tel_queue_pop_matching(uint8_t type, usos_tel_event_t *out_ev)
{
    if (out_ev == NULL) {
        return false;
    }
    q_lock();
    for (uint32_t i = 0U; i < s_count; ++i) {
        uint32_t idx = (s_head + i) % USOS_TEL_QUEUE_LEN;
        if (s_ring[idx].type == type) {
            *out_ev = s_ring[idx];
            remove_at_offset(i);
            q_unlock();
            return true;
        }
    }
    q_unlock();
    return false;
}

uint32_t usos_tel_queue_depth(void)
{
    q_lock();
    uint32_t d = s_count;
    q_unlock();
    return d;
}

void usos_tel_queue_fill_stats(usos_tel_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    q_lock();
    stats->queue_depth = s_count;
    stats->queue_capacity = (uint32_t)USOS_TEL_QUEUE_LEN;
    stats->queue_high_water = s_high_water;
    stats->events_enqueued = s_enqueued;
    stats->periodic_coalesced = s_periodic_coalesced;
    stats->periodic_dropped = s_periodic_dropped;
    stats->critical_dropped = s_critical_dropped;
    q_unlock();
}

uint32_t usos_tel_queue_static_ram(void)
{
    uint32_t bytes = (uint32_t)(sizeof(s_ring) + sizeof(s_head) + sizeof(s_count) +
                                sizeof(s_seq_counter) + sizeof(s_high_water) +
                                sizeof(s_enqueued) + sizeof(s_periodic_coalesced) +
                                sizeof(s_periodic_dropped) + sizeof(s_critical_dropped) +
                                sizeof(s_q_mutex));
    return bytes;
}
