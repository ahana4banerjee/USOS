#include "usos_hw_monitor.h"
#include <stddef.h>
#include <string.h>

static usos_hw_bus_stats_t s_bus_stats[USOS_MAX_BUS_INSTANCES];
static uint8_t s_bus_count = 0U;

static usos_hw_bus_stats_t *find_or_alloc_bus(usos_bus_type_t bus, uint8_t port)
{
    if (bus == USOS_BUS_NONE) {
        return NULL;
    }
    for (uint8_t i = 0U; i < s_bus_count; ++i) {
        if (s_bus_stats[i].bus == bus && s_bus_stats[i].port == port) {
            return &s_bus_stats[i];
        }
    }
    if (s_bus_count < USOS_MAX_BUS_INSTANCES) {
        usos_hw_bus_stats_t *st = &s_bus_stats[s_bus_count++];
        memset(st, 0, sizeof(*st));
        st->bus = bus;
        st->port = port;
        st->available = true;
        return st;
    }
    return NULL;
}

void usos_hw_monitor_init(void)
{
    memset(s_bus_stats, 0, sizeof(s_bus_stats));
    s_bus_count = 0U;
    /* Pre-register port 0 for all active bus types for backward-compatible lookups */
    for (uint8_t b = 1U; b <= USOS_ACTIVE_BUS_COUNT && s_bus_count < USOS_MAX_BUS_INSTANCES; ++b) {
        (void)find_or_alloc_bus((usos_bus_type_t)b, 0U);
    }
}

void usos_hw_monitor_record_bus_tx(usos_bus_type_t bus, uint8_t port,
                                   int32_t status_code, uint32_t now_ms)
{
    usos_hw_bus_stats_t *st = find_or_alloc_bus(bus, port);
    if (st == NULL) {
        return;
    }

    st->tx_count++;

    if (status_code == 0) {
        st->consecutive_errors = 0U;
        st->available = true;
    } else {
        st->error_count++;
        st->consecutive_errors++;
        st->last_error_code = status_code;
        st->last_error_ms = now_ms;
        if (status_code <= -2) {
            st->nack_or_timeout_count++;
        }
        if (st->consecutive_errors >= 3U) {
            st->available = false;
        }
    }
}

void usos_hw_monitor_record_tx(usos_bus_type_t bus, int32_t status_code, uint32_t now_ms)
{
    usos_hw_monitor_record_bus_tx(bus, 0U, status_code, now_ms);
}

void usos_hw_monitor_process(const usos_obs_event_t *ev)
{
    if (ev == NULL) {
        return;
    }
    usos_bus_type_t bus = (usos_bus_type_t)ev->component_id;
    usos_hw_monitor_record_bus_tx(bus, ev->channel_idx, ev->status_code, ev->timestamp_ms);
}

const usos_hw_bus_stats_t *usos_hw_monitor_get_port(usos_bus_type_t bus, uint8_t port)
{
    if (bus == USOS_BUS_NONE) {
        return NULL;
    }
    for (uint8_t i = 0U; i < s_bus_count; ++i) {
        if (s_bus_stats[i].bus == bus && s_bus_stats[i].port == port) {
            return &s_bus_stats[i];
        }
    }
    return NULL;
}

const usos_hw_bus_stats_t *usos_hw_monitor_get(usos_bus_type_t bus)
{
    return usos_hw_monitor_get_port(bus, 0U);
}

uint32_t usos_hw_monitor_static_ram(void)
{
    return (uint32_t)(sizeof(s_bus_stats) + sizeof(s_bus_count));
}
