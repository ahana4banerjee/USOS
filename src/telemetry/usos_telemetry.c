#include "usos_telemetry_internal.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_health_engine.h"
#include "usos_fault_history.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_pal_rtos.h"
#include <stdio.h>
#include <string.h>

#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD) && USOS_ENABLE_TELEMETRY
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static StackType_t s_tel_stack[USOS_TEL_TASK_STACK_SIZE / sizeof(StackType_t)];
static StaticTask_t s_tel_tcb;
static TaskHandle_t s_tel_task_handle = NULL;
static volatile uint32_t s_tel_stack_hwm = 0U;
#endif

static bool default_is_connected(void *ctx)
{
    (void)ctx;
    return usos_mqtt_client_is_connected();
}

static usos_tel_transport_t s_transport = {
    .is_connected = default_is_connected,
    .publish = usos_mqtt_client_publish,
    .ctx = NULL
};

static bool s_initialized = false;
static uint32_t s_fault_cursor = 0U;
static uint32_t s_adapt_cursor = 0U;
static uint32_t s_last_periodic_ms = 0U;
static usos_health_state_t s_last_sys_state = USOS_HEALTH_HEALTHY;
static uint32_t s_batches_published = 0U;
static uint32_t s_publish_failures = 0U;
static char s_json_buf[USOS_TEL_JSON_BUF_SIZE];
static usos_tel_event_t s_batch_buf[USOS_MAX_SENSORS > 8 ? USOS_MAX_SENSORS : 8];

static void on_recovery_event(uint8_t sensor_index, const usos_recovery_ctx_t *ctx,
                              const char *result_str, uint32_t now_ms)
{
    if (!s_initialized || ctx == NULL) {
        return;
    }

    usos_tel_event_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.timestamp_ms = now_ms;
    ev.type = (uint8_t)USOS_TEL_EV_RECOVERY;
    ev.priority = (uint8_t)USOS_TEL_PRIO_CRITICAL;
    ev.component_id = sensor_index;
    ev.data.recovery.state = (uint8_t)ctx->state;
    ev.data.recovery.tier = (uint8_t)ctx->current_tier;
    ev.data.recovery.fault_type = (uint8_t)ctx->trigger_fault;
    ev.data.recovery.attempt = ctx->retry_attempt;
    ev.data.recovery.isolated = ctx->isolated;
    if (result_str != NULL) {
        snprintf(ev.data.recovery.result, sizeof(ev.data.recovery.result), "%s", result_str);
    } else {
        snprintf(ev.data.recovery.result, sizeof(ev.data.recovery.result), "UNKNOWN");
    }

    (void)usos_tel_queue_push(&ev);
}

void usos_telemetry_init(const usos_tel_transport_t *transport_override)
{
    usos_tel_queue_init();

    if (transport_override != NULL) {
        s_transport = *transport_override;
    } else {
        s_transport.is_connected = default_is_connected;
        s_transport.publish = usos_mqtt_client_publish;
        s_transport.ctx = NULL;
    }

    s_fault_cursor = 0U;
    s_adapt_cursor = 0U;
    s_last_periodic_ms = 0U;
    s_last_sys_state = USOS_HEALTH_HEALTHY;
    s_batches_published = 0U;
    s_publish_failures = 0U;
    memset(s_json_buf, 0, sizeof(s_json_buf));

    usos_recovery_set_event_cb(on_recovery_event);
    s_initialized = true;
}

#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD) && USOS_ENABLE_TELEMETRY
static void usos_telemetry_task(void *arg)
{
    (void)arg;
    for (;;) {
        (void)usos_telemetry_flush_step(8U);
        s_tel_stack_hwm = (uint32_t)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t));
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
#endif

void usos_telemetry_start(void)
{
#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD) && USOS_ENABLE_TELEMETRY
    if (!s_initialized) {
        usos_telemetry_init(NULL);
    }
    usos_mqtt_client_start();
    if (s_tel_task_handle == NULL) {
        s_tel_task_handle = xTaskCreateStatic(
            usos_telemetry_task,
            "usos_tel_task",
            (uint32_t)(USOS_TEL_TASK_STACK_SIZE / sizeof(StackType_t)),
            NULL,
            USOS_TEL_TASK_PRIORITY,
            s_tel_stack,
            &s_tel_tcb);
    }
#endif
}

static void drain_fault_cursor(void)
{
    uint32_t total = usos_fault_history_total_recorded();
    uint32_t count = usos_fault_history_count();
    if (total <= s_fault_cursor || count == 0U) {
        return;
    }

    uint32_t oldest_seq = (total > count) ? (total - count) : 0U;
    if (s_fault_cursor < oldest_seq) {
        s_fault_cursor = oldest_seq;
    }

    while (s_fault_cursor < total) {
        uint32_t idx = s_fault_cursor - oldest_seq;
        usos_fault_event_t fe;
        if (usos_fault_history_get(idx, &fe)) {
            usos_tel_event_t ev;
            memset(&ev, 0, sizeof(ev));
            ev.timestamp_ms = fe.timestamp_ms;
            ev.type = (uint8_t)USOS_TEL_EV_FAULT;
            ev.priority = (uint8_t)USOS_TEL_PRIO_CRITICAL;
            ev.component_id = fe.component_id;
            ev.data.fault = fe;
            (void)usos_tel_queue_push(&ev);
        }
        s_fault_cursor++;
    }
}

static void drain_adaptive_cursor(void)
{
    uint32_t total = usos_adaptive_trace_total();
    uint32_t count = usos_adaptive_trace_count();
    if (total <= s_adapt_cursor || count == 0U) {
        return;
    }

    uint32_t oldest_seq = (total > count) ? (total - count) : 0U;
    if (s_adapt_cursor < oldest_seq) {
        s_adapt_cursor = oldest_seq;
    }

    while (s_adapt_cursor < total) {
        uint32_t idx = s_adapt_cursor - oldest_seq;
        usos_adaptive_trace_event_t ae;
        if (usos_adaptive_trace_get(idx, &ae)) {
            usos_tel_event_t ev;
            memset(&ev, 0, sizeof(ev));
            ev.timestamp_ms = ae.timestamp_ms;
            ev.type = (uint8_t)USOS_TEL_EV_ADAPTIVE;
            ev.priority = (uint8_t)USOS_TEL_PRIO_CRITICAL;
            ev.component_id = ae.sensor_index;
            ev.data.adaptive = ae;
            (void)usos_tel_queue_push(&ev);
        }
        s_adapt_cursor++;
    }
}

static void push_periodic_snapshots(uint32_t now_ms)
{
    uint8_t count = usos_registry_count();

    for (uint8_t i = 0U; i < count; ++i) {
        const usos_sensor_entry_t *entry = usos_registry_get(i);
        const usos_sensor_stats_t *st = usos_observation_get_sensor(i);
        const usos_component_health_t *ch = usos_health_engine_get_component(i);
        if (entry == NULL || st == NULL) {
            continue;
        }

        usos_tel_event_t ev;
        memset(&ev, 0, sizeof(ev));
        ev.timestamp_ms = now_ms;
        ev.type = (uint8_t)USOS_TEL_EV_SENSOR_SNAPSHOT;
        ev.priority = (uint8_t)USOS_TEL_PRIO_PERIODIC;
        ev.component_id = i;
        ev.data.sensor.value = st->last_value;
        ev.data.sensor.status_code = (st->consecutive_errors == 0U) ? 0 : -1;
        ev.data.sensor.latency_us = st->avg_latency_us;
        ev.data.sensor.interval_ms = usos_adaptive_get_interval_ms(i);
        ev.data.sensor.success_reads = st->success_reads;
        ev.data.sensor.error_reads = st->error_reads;
        ev.data.sensor.timeout_count = st->timeout_count;
        ev.data.sensor.cache_hits = entry->cache_hits;
        ev.data.sensor.cache_misses = entry->cache_misses;
        ev.data.sensor.health_score = (ch != NULL) ? ch->score : entry->health_score;
        ev.data.sensor.health_state = (ch != NULL) ? (uint8_t)ch->state : (uint8_t)entry->state;
        ev.data.sensor.comm_ok = (st->consecutive_errors == 0U);
        (void)usos_tel_queue_push(&ev);
    }

    const usos_system_health_t *sh = usos_health_engine_get_system();
    if (sh != NULL) {
        usos_tel_event_t hev;
        memset(&hev, 0, sizeof(hev));
        hev.timestamp_ms = now_ms;
        hev.type = (uint8_t)USOS_TEL_EV_HEALTH_SNAPSHOT;
        hev.priority = (uint8_t)USOS_TEL_PRIO_PERIODIC;
        hev.component_id = USOS_SYSTEM_COMPONENT_ID;
        hev.data.health.score = sh->score;
        hev.data.health.state = (uint8_t)sh->state;
        hev.data.health.degraded_components = sh->degraded_components;
        hev.data.health.faulted_components = sh->faulted_components;
        hev.data.health.factors = sh->factors;
        hev.data.health.comp_count = count;
        for (uint8_t i = 0U; i < count && i < USOS_MAX_SENSORS; ++i) {
            const usos_component_health_t *ch = usos_health_engine_get_component(i);
            const usos_sensor_entry_t *e = usos_registry_get(i);
            hev.data.health.comp_scores[i] = (ch != NULL) ? ch->score : 0U;
            hev.data.health.comp_states[i] = (ch != NULL) ? (uint8_t)ch->state : 0U;
            hev.data.health.comp_faults[i] = (e != NULL) ? e->fault_count : 0U;
        }
        (void)usos_tel_queue_push(&hev);
    }

    const usos_runtime_stats_t *rt = usos_observation_get_runtime();
    const usos_resource_stats_t *rs = usos_observation_get_resource();
    if (rt != NULL && rs != NULL) {
        usos_tel_event_t rev;
        memset(&rev, 0, sizeof(rev));
        rev.timestamp_ms = now_ms;
        rev.type = (uint8_t)USOS_TEL_EV_RUNTIME_SNAPSHOT;
        rev.priority = (uint8_t)USOS_TEL_PRIO_PERIODIC;
        rev.component_id = USOS_SYSTEM_COMPONENT_ID;
        rev.data.runtime.uptime_ms = now_ms;
        rev.data.runtime.task_count = rt->task_count;
        rev.data.runtime.cpu_permille = rt->total_cpu_permille;
        rev.data.runtime.free_heap_bytes = rt->free_heap_bytes;
        rev.data.runtime.min_free_heap_bytes = rt->min_free_heap_bytes;
        rev.data.runtime.usos_static_ram_bytes = rs->static_ram_bytes + usos_telemetry_static_ram();
        rev.data.runtime.obs_queue_depth = rs->obs_queue_depth;
        rev.data.runtime.obs_queue_peak = rs->obs_queue_peak;
        rev.data.runtime.obs_queue_drops = rs->obs_queue_drops;
        rev.data.runtime.tracked_count = rt->tracked_count;
        for (uint8_t i = 0U; i < rt->tracked_count && i < USOS_MAX_TRACKED_TASKS; ++i) {
            rev.data.runtime.tasks[i] = rt->tasks[i];
        }
        (void)usos_tel_queue_push(&rev);
    }
}

void usos_telemetry_tick(uint32_t now_ms)
{
    if (!s_initialized) {
        return;
    }

    /* Always capture critical events immediately */
    drain_fault_cursor();
    drain_adaptive_cursor();

    const usos_system_health_t *sh = usos_health_engine_get_system();
    if (sh != NULL && sh->state != s_last_sys_state) {
        usos_tel_event_t tev;
        memset(&tev, 0, sizeof(tev));
        tev.timestamp_ms = now_ms;
        tev.type = (uint8_t)USOS_TEL_EV_HEALTH_TRANSITION;
        tev.priority = (uint8_t)USOS_TEL_PRIO_CRITICAL;
        tev.component_id = USOS_SYSTEM_COMPONENT_ID;
        tev.data.health_trans.prev_state = (uint8_t)s_last_sys_state;
        tev.data.health_trans.new_state = (uint8_t)sh->state;
        tev.data.health_trans.score = sh->score;
        (void)usos_tel_queue_push(&tev);
        s_last_sys_state = sh->state;
    }

    if (s_last_periodic_ms == 0U ||
        (uint32_t)(now_ms - s_last_periodic_ms) >= (uint32_t)USOS_TEL_PUBLISH_PERIOD_MS) {
        s_last_periodic_ms = now_ms;
        push_periodic_snapshots(now_ms);
    }
}

bool usos_telemetry_push_event(const usos_tel_event_t *ev)
{
    if (!s_initialized) {
        return false;
    }
    return usos_tel_queue_push(ev);
}

static bool is_critical_event_type(uint8_t type)
{
    return (type == (uint8_t)USOS_TEL_EV_FAULT ||
            type == (uint8_t)USOS_TEL_EV_RECOVERY ||
            type == (uint8_t)USOS_TEL_EV_ADAPTIVE ||
            type == (uint8_t)USOS_TEL_EV_HEALTH_TRANSITION);
}

uint32_t usos_telemetry_flush_step(uint32_t max_batches)
{
    if (!s_initialized || s_transport.is_connected == NULL || s_transport.publish == NULL) {
        return 0U;
    }
    if (!s_transport.is_connected(s_transport.ctx)) {
        return 0U;
    }

    uint32_t published = 0U;
    char topic[64];

    while (published < max_batches && usos_tel_queue_depth() > 0U) {
        usos_tel_event_t head;
        if (!usos_tel_queue_peek(&head)) {
            break;
        }

        size_t len = 0U;
        int qos = 0;
        bool retain = false;

        if (head.type == (uint8_t)USOS_TEL_EV_SENSOR_SNAPSHOT) {
            size_t cap = sizeof(s_batch_buf) / sizeof(s_batch_buf[0]);
            size_t cnt = 0U;
            while (cnt < cap && usos_tel_queue_pop_matching((uint8_t)USOS_TEL_EV_SENSOR_SNAPSHOT,
                                                            &s_batch_buf[cnt])) {
                cnt++;
            }
            if (cnt > 0U) {
                len = usos_tel_serialize_sensors_batch(s_json_buf, sizeof(s_json_buf), s_batch_buf, cnt);
                snprintf(topic, sizeof(topic), "usos/%s/sensors", usos_registry_device_id());
            }
        } else if (is_critical_event_type(head.type)) {
            size_t cap = sizeof(s_batch_buf) / sizeof(s_batch_buf[0]);
            size_t cnt = 0U;
            usos_tel_event_t tmp;
            while (cnt < cap && usos_tel_queue_peek(&tmp) && is_critical_event_type(tmp.type)) {
                if (usos_tel_queue_pop(&s_batch_buf[cnt])) {
                    cnt++;
                } else {
                    break;
                }
            }
            if (cnt > 0U) {
                len = usos_tel_serialize_events_batch(s_json_buf, sizeof(s_json_buf), s_batch_buf, cnt);
                snprintf(topic, sizeof(topic), "usos/%s/events", usos_registry_device_id());
                qos = 1;
            }
        } else if (head.type == (uint8_t)USOS_TEL_EV_HEALTH_SNAPSHOT) {
            if (usos_tel_queue_pop(&head)) {
                len = usos_tel_serialize_health(s_json_buf, sizeof(s_json_buf), &head);
                snprintf(topic, sizeof(topic), "usos/%s/health", usos_registry_device_id());
            }
        } else if (head.type == (uint8_t)USOS_TEL_EV_RUNTIME_SNAPSHOT) {
            if (usos_tel_queue_pop(&head)) {
                usos_tel_stats_t stats;
                usos_telemetry_get_stats(&stats);
                len = usos_tel_serialize_runtime(s_json_buf, sizeof(s_json_buf), &head, &stats);
                snprintf(topic, sizeof(topic), "usos/%s/runtime", usos_registry_device_id());
            }
        } else if (head.type == (uint8_t)USOS_TEL_EV_DEVICE_META) {
            if (usos_tel_queue_pop(&head)) {
                len = usos_tel_serialize_register(s_json_buf, sizeof(s_json_buf), head.timestamp_ms);
                snprintf(topic, sizeof(topic), "usos/%s/register", usos_registry_device_id());
                qos = 1;
                retain = true;
            }
        } else {
            (void)usos_tel_queue_pop(&head);
        }

        if (len > 0U) {
            if (s_transport.publish(topic, s_json_buf, len, qos, retain, s_transport.ctx) == 0) {
                s_batches_published++;
                published++;
            } else {
                s_publish_failures++;
                break;
            }
        }
    }

    return published;
}

void usos_telemetry_get_stats(usos_tel_stats_t *out_stats)
{
    if (out_stats == NULL) {
        return;
    }
    memset(out_stats, 0, sizeof(*out_stats));
    usos_tel_queue_fill_stats(out_stats);
    out_stats->batches_published = s_batches_published;
    out_stats->publish_failures = s_publish_failures;
    out_stats->reconnect_count = usos_mqtt_client_reconnect_count();
    out_stats->mqtt_connected = (s_transport.is_connected != NULL)
                                ? s_transport.is_connected(s_transport.ctx)
                                : false;
#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD) && USOS_ENABLE_TELEMETRY
    out_stats->tel_task_stack_hwm_bytes = s_tel_stack_hwm;
#endif
}

uint32_t usos_telemetry_static_ram(void)
{
    uint32_t bytes = (uint32_t)(sizeof(s_transport) + sizeof(s_initialized) +
                                sizeof(s_fault_cursor) + sizeof(s_adapt_cursor) +
                                sizeof(s_last_periodic_ms) + sizeof(s_last_sys_state) +
                                sizeof(s_batches_published) + sizeof(s_publish_failures) +
                                sizeof(s_json_buf) + sizeof(s_batch_buf));
#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD) && USOS_ENABLE_TELEMETRY
    bytes += (uint32_t)(sizeof(s_tel_stack) + sizeof(s_tel_tcb) +
                        sizeof(s_tel_task_handle) + sizeof(s_tel_stack_hwm));
#endif
    bytes += usos_tel_queue_static_ram() + usos_mqtt_client_static_ram();
    return bytes;
}
