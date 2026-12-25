#include "usos_observation.h"
#include "usos_sensor_monitor.h"
#include "usos_hw_monitor.h"
#include "usos_runtime_monitor.h"
#include "usos_resource_monitor.h"
#include "usos_reliability.h"
#include "usos_adaptive.h"
#include "usos_registry.h"
#include "usos_pal_rtos.h"
#include <stddef.h>
#include <stdio.h>

static uint32_t s_last_tick_ms = 0U;

void usos_observation_init(void)
{
    usos_sensor_monitor_init();
    usos_hw_monitor_init();
    usos_runtime_monitor_init();
    usos_resource_monitor_init();
    s_last_tick_ms = 0U;
}

void usos_observation_process_event(const usos_obs_event_t *ev)
{
    if (ev == NULL) {
        return;
    }

    switch (ev->domain) {
        case USOS_OBS_SENSOR: {
            usos_sensor_monitor_process(ev);
            /* Propagate non-cached sensor transaction status to its underlying bus */
            if ((ev->flags & USOS_OBS_FLAG_FROM_CACHE) == 0U && ev->channel_idx == 0U) {
                const usos_sensor_entry_t *entry = usos_registry_get(ev->component_id);
                if (entry != NULL && entry->config != NULL) {
                    usos_hw_monitor_record_bus_tx(entry->config->bus, entry->config->bus_port,
                                                  ev->status_code, ev->timestamp_ms);
                }
            }
            usos_reliability_on_sensor_event(ev->component_id, ev->timestamp_ms);
            usos_adaptive_on_sensor_event(ev->component_id, ev->timestamp_ms);
            break;
        }
        case USOS_OBS_HARDWARE:
            usos_hw_monitor_process(ev);
            break;
        case USOS_OBS_RUNTIME:
        case USOS_OBS_RESOURCE:
        default:
            break;
    }
}

void usos_observation_tick(uint32_t now_ms)
{
    if (s_last_tick_ms != 0U && (now_ms - s_last_tick_ms) < (uint32_t)USOS_OBS_PERIOD_MS) {
        return;
    }
    s_last_tick_ms = now_ms;

    usos_sensor_monitor_check_missed(now_ms);
    usos_runtime_monitor_sample(now_ms);
    const usos_runtime_stats_t *rt = usos_runtime_monitor_get();
    usos_reliability_tick(now_ms);
    usos_adaptive_tick(now_ms);
    usos_resource_monitor_sample(rt);

#if USOS_OBS_LOG_SUMMARY
    const usos_resource_stats_t *res = usos_resource_monitor_get();
    const usos_system_health_t *sys = usos_health_engine_get_system();
    if (rt != NULL && res != NULL && sys != NULL) {
        uint16_t cpu_whole = (rt->total_cpu_permille == 0xFFFFU) ? 255U : (rt->total_cpu_permille / 10U);
        uint16_t cpu_tenths = (rt->total_cpu_permille == 0xFFFFU) ? 0U : (rt->total_cpu_permille % 10U);
        usos_pal_log("USOS_OBS",
                     "health=%u(%s) faults=%lu | tasks=%u cpu=%u.%u%% heap=%luB | ram=%luB q=%lu/%lu/%u drops=%lu hwm=%luB",
                     (unsigned)sys->score,
                     usos_health_state_str(sys->state),
                     (unsigned long)usos_fault_history_total_recorded(),
                     (unsigned)rt->task_count,
                     (unsigned)cpu_whole,
                     (unsigned)cpu_tenths,
                     (unsigned long)rt->free_heap_bytes,
                     (unsigned long)res->static_ram_bytes,
                     (unsigned long)res->obs_queue_interval_peak,
                     (unsigned long)res->obs_queue_peak,
                     (unsigned)USOS_OBS_QUEUE_LEN,
                     (unsigned long)res->obs_queue_drops,
                     (unsigned long)res->usos_task_stack_hwm_bytes);
    }

    uint8_t scount = usos_registry_count();
    for (uint8_t si = 0U; si < scount; ++si) {
        const usos_sensor_entry_t *se = usos_registry_get(si);
        const usos_sensor_stats_t *ss = usos_sensor_monitor_get(si);
        if (se == NULL || se->config == NULL || ss == NULL) {
            continue;
        }
        uint8_t n_ch = (se->config->channel_count > 0U && se->config->channel_count <= USOS_MAX_CHANNELS)
                           ? se->config->channel_count : 1U;
        char ch_buf[160];
        size_t pos = 0U;
        ch_buf[0] = '\0';
        for (uint8_t ch = 0U; ch < n_ch && pos + 24U < sizeof(ch_buf); ++ch) {
            const char *cname = (se->config->channels[ch].name != NULL) ? se->config->channels[ch].name : "val";
            const char *cunit = (se->config->channels[ch].unit != NULL) ? se->config->channels[ch].unit : "";
            int n = snprintf(ch_buf + pos, sizeof(ch_buf) - pos, "%s%s=%.2f%s(%s)",
                             (ch > 0U) ? " " : "",
                             cname,
                             (double)ss->channels[ch].last_value,
                             cunit,
                             ss->channels[ch].valid ? "ok" : "inv");
            if (n > 0) {
                pos += (size_t)n;
            }
        }
        usos_pal_log("USOS_SENS", "%s[%s] state=%s reads=%lu err=%lu | %s",
                     se->config->id != NULL ? se->config->id : "sensor",
                     usos_registry_sensor_type_str(se->config->type),
                     usos_health_state_str(se->state),
                     (unsigned long)ss->total_reads,
                     (unsigned long)ss->error_reads,
                     ch_buf);
    }
#endif
}

uint32_t usos_observation_static_ram(void)
{
    return (uint32_t)sizeof(s_last_tick_ms);
}

const usos_sensor_stats_t *usos_observation_get_sensor(uint8_t sensor_index)
{
    return usos_sensor_monitor_get(sensor_index);
}

const usos_hw_bus_stats_t *usos_observation_get_bus(usos_bus_type_t bus)
{
    return usos_hw_monitor_get(bus);
}

const usos_runtime_stats_t *usos_observation_get_runtime(void)
{
    return usos_runtime_monitor_get();
}

const usos_resource_stats_t *usos_observation_get_resource(void)
{
    return usos_resource_monitor_get();
}
