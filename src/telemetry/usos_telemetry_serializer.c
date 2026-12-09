#include "usos_telemetry_internal.h"
#include "usos_registry.h"
#include "usos_health_engine.h"
#include "usos_fault_detector.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static bool appendf(char *buf, size_t buf_sz, size_t *pos, const char *fmt, ...)
{
    if (buf == NULL || pos == NULL || *pos >= buf_sz) {
        return false;
    }
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *pos, buf_sz - *pos, fmt, ap);
    va_end(ap);

    if (n < 0 || (size_t)n >= (buf_sz - *pos)) {
        return false;
    }
    *pos += (size_t)n;
    return true;
}

static float sanitize_float(float v)
{
    return (isnan(v) || isinf(v)) ? 0.0f : v;
}

size_t usos_tel_serialize_status(char *buf, size_t buf_sz, bool online, uint32_t ts_ms)
{
    if (buf == NULL || buf_sz == 0U) {
        return 0U;
    }
    size_t pos = 0U;
    if (!appendf(buf, buf_sz, &pos,
                 "{\"schema\":1,\"device_id\":\"%s\",\"status\":\"%s\",\"ts_ms\":%lu}",
                 usos_registry_device_id(), online ? "online" : "offline",
                 (unsigned long)ts_ms)) {
        return 0U;
    }
    return pos;
}

size_t usos_tel_serialize_register(char *buf, size_t buf_sz, uint32_t uptime_ms)
{
    if (buf == NULL || buf_sz == 0U) {
        return 0U;
    }
    size_t pos = 0U;
    if (!appendf(buf, buf_sz, &pos,
                 "{\"schema\":1,\"device_id\":\"%s\",\"board\":\"%s\","
                 "\"fw_version\":\"%s\",\"ts_ms\":%lu,\"uptime_ms\":%lu,\"sensors\":[",
                 usos_registry_device_id(),
                 usos_registry_board_str(usos_registry_board()),
                 USOS_FW_VERSION,
                 (unsigned long)uptime_ms,
                 (unsigned long)uptime_ms)) {
        return 0U;
    }

    uint8_t count = usos_registry_count();
    bool first = true;
    for (uint8_t i = 0U; i < count; ++i) {
        const usos_sensor_entry_t *e = usos_registry_get(i);
        if (e == NULL || e->config == NULL) {
            continue;
        }
        const usos_sensor_config_t *c = e->config;
        if (!appendf(buf, buf_sz, &pos,
                     "%s{\"idx\":%u,\"id\":\"%s\",\"type\":\"%s\",\"bus\":\"%s\","
                     "\"pin_or_addr\":%u,\"min_ms\":%lu,\"max_ms\":%lu,"
                     "\"req_ms\":%lu,\"adaptive\":%s,\"cache\":%s}",
                     first ? "" : ",",
                     (unsigned)i,
                     (c->id != NULL) ? c->id : "unknown",
                     usos_registry_sensor_type_str(c->type),
                     usos_registry_bus_str(c->bus),
                     (unsigned)c->address_or_pin,
                     (unsigned long)c->min_rate_ms,
                     (unsigned long)c->max_rate_ms,
                     (unsigned long)c->required_rate_ms,
                     c->adaptive_allowed ? "true" : "false",
                     c->cache_enabled ? "true" : "false")) {
            return 0U;
        }
        first = false;
    }

    if (!appendf(buf, buf_sz, &pos, "]}")) {
        return 0U;
    }
    return pos;
}

size_t usos_tel_serialize_sensors_batch(char *buf, size_t buf_sz,
                                        const usos_tel_event_t *events, size_t count)
{
    if (buf == NULL || buf_sz == 0U || events == NULL || count == 0U) {
        return 0U;
    }
    size_t pos = 0U;
    const usos_tel_event_t *first_ev = &events[0];
    if (!appendf(buf, buf_sz, &pos,
                 "{\"schema\":1,\"device_id\":\"%s\",\"seq\":%lu,"
                 "\"ts_ms\":%lu,\"prio\":\"PERIODIC\",\"type\":\"sensors_batch\",\"items\":[",
                 usos_registry_device_id(),
                 (unsigned long)first_ev->seq,
                 (unsigned long)first_ev->timestamp_ms)) {
        return 0U;
    }

    size_t written = 0U;
    for (size_t i = 0U; i < count; ++i) {
        const usos_tel_event_t *ev = &events[i];
        const usos_sensor_entry_t *e = usos_registry_get(ev->component_id);
        const char *sid = (e != NULL && e->config != NULL && e->config->id != NULL)
                          ? e->config->id : "unknown";
        const usos_tel_sensor_payload_t *s = &ev->data.sensor;

        size_t checkpoint = pos;
        if (!appendf(buf, buf_sz, &pos,
                     "%s{\"id\":\"%s\",\"idx\":%u,\"val\":%.2f,\"rc\":%ld,"
                     "\"comm_ok\":%s,\"lat_us\":%lu,\"interval_ms\":%lu,"
                     "\"score\":%u,\"state\":\"%s\",\"ok_cnt\":%lu,"
                     "\"err_cnt\":%lu,\"to_cnt\":%lu,\"cache_hits\":%lu,"
                     "\"cache_misses\":%lu}",
                     (written == 0U) ? "" : ",",
                     sid,
                     (unsigned)ev->component_id,
                     (double)sanitize_float(s->value),
                     (long)s->status_code,
                     s->comm_ok ? "true" : "false",
                     (unsigned long)s->latency_us,
                     (unsigned long)s->interval_ms,
                     (unsigned)s->health_score,
                     usos_health_state_str((usos_health_state_t)s->health_state),
                     (unsigned long)s->success_reads,
                     (unsigned long)s->error_reads,
                     (unsigned long)s->timeout_count,
                     (unsigned long)s->cache_hits,
                     (unsigned long)s->cache_misses) ||
            (pos + 3U >= buf_sz)) {
            pos = checkpoint;
            break;
        }
        written++;
    }

    if (written == 0U || !appendf(buf, buf_sz, &pos, "]}")) {
        return 0U;
    }
    return pos;
}

size_t usos_tel_serialize_health(char *buf, size_t buf_sz, const usos_tel_event_t *ev)
{
    if (buf == NULL || buf_sz == 0U || ev == NULL) {
        return 0U;
    }
    const usos_tel_health_payload_t *h = &ev->data.health;
    size_t pos = 0U;
    if (!appendf(buf, buf_sz, &pos,
                 "{\"schema\":1,\"device_id\":\"%s\",\"seq\":%lu,\"ts_ms\":%lu,"
                 "\"prio\":\"PERIODIC\",\"type\":\"health\",\"score\":%u,"
                 "\"state\":\"%s\",\"degraded\":%u,\"faulted\":%u,"
                 "\"factors\":{\"comm\":%u,\"validity\":%u,\"latency\":%u,"
                 "\"freshness\":%u,\"runtime\":%u,\"memory\":%u},\"components\":[",
                 usos_registry_device_id(),
                 (unsigned long)ev->seq,
                 (unsigned long)ev->timestamp_ms,
                 (unsigned)h->score,
                 usos_health_state_str((usos_health_state_t)h->state),
                 (unsigned)h->degraded_components,
                 (unsigned)h->faulted_components,
                 (unsigned)h->factors.comm_success_score,
                 (unsigned)h->factors.validity_score,
                 (unsigned)h->factors.latency_score,
                 (unsigned)h->factors.freshness_score,
                 (unsigned)h->factors.runtime_score,
                 (unsigned)h->factors.memory_score)) {
        return 0U;
    }

    for (uint8_t i = 0U; i < h->comp_count && i < USOS_MAX_SENSORS; ++i) {
        const usos_sensor_entry_t *e = usos_registry_get(i);
        const char *sid = (e != NULL && e->config != NULL && e->config->id != NULL)
                          ? e->config->id : "unknown";
        if (!appendf(buf, buf_sz, &pos,
                     "%s{\"id\":\"%s\",\"idx\":%u,\"score\":%u,\"state\":\"%s\",\"faults\":%lu}",
                     (i == 0U) ? "" : ",",
                     sid,
                     (unsigned)i,
                     (unsigned)h->comp_scores[i],
                     usos_health_state_str((usos_health_state_t)h->comp_states[i]),
                     (unsigned long)h->comp_faults[i])) {
            return 0U;
        }
    }

    if (!appendf(buf, buf_sz, &pos, "]}")) {
        return 0U;
    }
    return pos;
}

size_t usos_tel_serialize_runtime(char *buf, size_t buf_sz,
                                  const usos_tel_event_t *ev,
                                  const usos_tel_stats_t *tel_stats)
{
    if (buf == NULL || buf_sz == 0U || ev == NULL || tel_stats == NULL) {
        return 0U;
    }
    const usos_tel_runtime_payload_t *r = &ev->data.runtime;
    double cpu_pct = (r->cpu_permille == 0xFFFFU) ? -1.0 : ((double)r->cpu_permille / 10.0);

    size_t pos = 0U;
    if (!appendf(buf, buf_sz, &pos,
                 "{\"schema\":1,\"device_id\":\"%s\",\"seq\":%lu,\"ts_ms\":%lu,"
                 "\"prio\":\"PERIODIC\",\"type\":\"runtime\",\"uptime_ms\":%lu,"
                 "\"task_count\":%u,\"cpu_pct\":%.1f,\"free_heap\":%lu,"
                 "\"min_heap\":%lu,\"usos_ram\":%lu,"
                 "\"obs_q\":{\"depth\":%lu,\"peak\":%lu,\"drops\":%lu},"
                 "\"tel_q\":{\"depth\":%lu,\"hwm\":%lu,\"p_coal\":%lu,"
                 "\"p_drop\":%lu,\"c_drop\":%lu,\"stack_hwm\":%lu},\"tasks\":[",
                 usos_registry_device_id(),
                 (unsigned long)ev->seq,
                 (unsigned long)ev->timestamp_ms,
                 (unsigned long)r->uptime_ms,
                 (unsigned)r->task_count,
                 cpu_pct,
                 (unsigned long)r->free_heap_bytes,
                 (unsigned long)r->min_free_heap_bytes,
                 (unsigned long)r->usos_static_ram_bytes,
                 (unsigned long)r->obs_queue_depth,
                 (unsigned long)r->obs_queue_peak,
                 (unsigned long)r->obs_queue_drops,
                 (unsigned long)tel_stats->queue_depth,
                 (unsigned long)tel_stats->queue_high_water,
                 (unsigned long)tel_stats->periodic_coalesced,
                 (unsigned long)tel_stats->periodic_dropped,
                 (unsigned long)tel_stats->critical_dropped,
                 (unsigned long)tel_stats->tel_task_stack_hwm_bytes)) {
        return 0U;
    }

    for (uint8_t i = 0U; i < r->tracked_count && i < USOS_MAX_TRACKED_TASKS; ++i) {
        const usos_task_info_t *t = &r->tasks[i];
        double tcpu = (t->cpu_permille == 0xFFFFU) ? -1.0 : ((double)t->cpu_permille / 10.0);
        size_t checkpoint = pos;
        if (!appendf(buf, buf_sz, &pos,
                     "%s{\"name\":\"%s\",\"state\":%u,\"cpu_pct\":%.1f,\"hwm\":%lu}",
                     (i == 0U) ? "" : ",",
                     t->name,
                     (unsigned)t->state,
                     tcpu,
                     (unsigned long)t->stack_hwm_bytes) ||
            (pos + 3U >= buf_sz)) {
            pos = checkpoint;
            break;
        }
    }

    if (!appendf(buf, buf_sz, &pos, "]}")) {
        return 0U;
    }
    return pos;
}

static const char *severity_str(uint8_t sev)
{
    switch ((usos_fault_severity_t)sev) {
        case USOS_SEV_INFO:     return "INFO";
        case USOS_SEV_WARNING:  return "WARNING";
        case USOS_SEV_ERROR:    return "ERROR";
        case USOS_SEV_CRITICAL: return "CRITICAL";
        default:                return "UNKNOWN";
    }
}

static const char *comp_name_for_id(uint8_t comp_id, char *scratch, size_t scratch_sz)
{
    if (comp_id == USOS_SYSTEM_COMPONENT_ID) {
        return "system";
    }
    const usos_sensor_entry_t *e = usos_registry_get(comp_id);
    if (e != NULL && e->config != NULL && e->config->id != NULL) {
        return e->config->id;
    }
    snprintf(scratch, scratch_sz, "comp_%u", (unsigned)comp_id);
    return scratch;
}

size_t usos_tel_serialize_events_batch(char *buf, size_t buf_sz,
                                       const usos_tel_event_t *events, size_t count)
{
    if (buf == NULL || buf_sz == 0U || events == NULL || count == 0U) {
        return 0U;
    }
    size_t pos = 0U;
    const usos_tel_event_t *first_ev = &events[0];
    if (!appendf(buf, buf_sz, &pos,
                 "{\"schema\":1,\"device_id\":\"%s\",\"seq\":%lu,"
                 "\"ts_ms\":%lu,\"prio\":\"CRITICAL\",\"type\":\"events_batch\",\"events\":[",
                 usos_registry_device_id(),
                 (unsigned long)first_ev->seq,
                 (unsigned long)first_ev->timestamp_ms)) {
        return 0U;
    }

    size_t written = 0U;
    char comp_buf[24];
    for (size_t i = 0U; i < count; ++i) {
        const usos_tel_event_t *ev = &events[i];
        size_t checkpoint = pos;
        bool ok = false;

        if (ev->type == (uint8_t)USOS_TEL_EV_FAULT) {
            const usos_fault_event_t *f = &ev->data.fault;
            const char *cname = comp_name_for_id(f->component_id, comp_buf, sizeof(comp_buf));
            ok = appendf(buf, buf_sz, &pos,
                         "%s{\"kind\":\"FAULT\",\"seq\":%lu,\"ts_ms\":%lu,"
                         "\"comp\":\"%s\",\"comp_id\":%u,\"fault\":\"%s\","
                         "\"sev\":\"%s\",\"rc\":%ld,\"ctx\":%lu}",
                         (written == 0U) ? "" : ",",
                         (unsigned long)ev->seq,
                         (unsigned long)f->timestamp_ms,
                         cname,
                         (unsigned)f->component_id,
                         usos_fault_type_str((usos_fault_type_t)f->fault_type),
                         severity_str(f->severity),
                         (long)f->status_code,
                         (unsigned long)f->context_value);
        } else if (ev->type == (uint8_t)USOS_TEL_EV_RECOVERY) {
            const usos_tel_recovery_payload_t *r = &ev->data.recovery;
            const char *cname = comp_name_for_id(ev->component_id, comp_buf, sizeof(comp_buf));
            ok = appendf(buf, buf_sz, &pos,
                         "%s{\"kind\":\"RECOVERY\",\"seq\":%lu,\"ts_ms\":%lu,"
                         "\"comp\":\"%s\",\"comp_id\":%u,\"state\":\"%s\","
                         "\"tier\":\"%s\",\"fault\":\"%s\",\"attempt\":%u,"
                         "\"result\":\"%s\",\"isolated\":%s}",
                         (written == 0U) ? "" : ",",
                         (unsigned long)ev->seq,
                         (unsigned long)ev->timestamp_ms,
                         cname,
                         (unsigned)ev->component_id,
                         usos_recovery_state_str((usos_recovery_state_t)r->state),
                         usos_recovery_tier_str((usos_recovery_tier_t)r->tier),
                         usos_fault_type_str((usos_fault_type_t)r->fault_type),
                         (unsigned)r->attempt,
                         r->result,
                         r->isolated ? "true" : "false");
        } else if (ev->type == (uint8_t)USOS_TEL_EV_ADAPTIVE) {
            const usos_adaptive_trace_event_t *a = &ev->data.adaptive;
            const char *cname = comp_name_for_id(a->sensor_index, comp_buf, sizeof(comp_buf));
            ok = appendf(buf, buf_sz, &pos,
                         "%s{\"kind\":\"ADAPTIVE\",\"seq\":%lu,\"ts_ms\":%lu,"
                         "\"comp\":\"%s\",\"comp_id\":%u,\"old_ms\":%lu,"
                         "\"new_ms\":%lu,\"old_mode\":\"%s\",\"new_mode\":\"%s\","
                         "\"reason\":\"%s\"}",
                         (written == 0U) ? "" : ",",
                         (unsigned long)ev->seq,
                         (unsigned long)a->timestamp_ms,
                         cname,
                         (unsigned)a->sensor_index,
                         (unsigned long)a->old_interval_ms,
                         (unsigned long)a->new_interval_ms,
                         usos_adaptive_mode_str((usos_adaptive_mode_t)a->prev_mode),
                         usos_adaptive_mode_str((usos_adaptive_mode_t)a->new_mode),
                         usos_adaptive_reason_str((usos_adaptive_reason_t)a->reason));
        } else if (ev->type == (uint8_t)USOS_TEL_EV_HEALTH_TRANSITION) {
            const usos_tel_health_trans_payload_t *ht = &ev->data.health_trans;
            ok = appendf(buf, buf_sz, &pos,
                         "%s{\"kind\":\"HEALTH_TRANSITION\",\"seq\":%lu,\"ts_ms\":%lu,"
                         "\"comp\":\"system\",\"comp_id\":255,\"prev_state\":\"%s\","
                         "\"new_state\":\"%s\",\"score\":%u}",
                         (written == 0U) ? "" : ",",
                         (unsigned long)ev->seq,
                         (unsigned long)ev->timestamp_ms,
                         usos_health_state_str((usos_health_state_t)ht->prev_state),
                         usos_health_state_str((usos_health_state_t)ht->new_state),
                         (unsigned)ht->score);
        }

        if (!ok || (pos + 3U >= buf_sz)) {
            pos = checkpoint;
            break;
        }
        written++;
    }

    if (written == 0U || !appendf(buf, buf_sz, &pos, "]}")) {
        return 0U;
    }
    return pos;
}
