#include "usos_types.h"
#include "usos_registry.h"
#include "usos_resource_monitor.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_pal_rtos.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

typedef int (*usos_real_read_fn_t)(float *out_val, void *ctx);

static uint32_t s_last_auto_poll_ms[USOS_MAX_SENSORS];
static bool s_auto_poll_init = false;

static int resolve_sensor_index(const char *symbol_or_id)
{
    int idx = usos_registry_find_by_symbol(symbol_or_id);
    if (idx < 0) {
        idx = usos_registry_find_by_id(symbol_or_id);
    }
    return idx;
}

static float channel_to_float(const usos_channel_value_t *ch)
{
    if (ch == NULL) {
        return 0.0f;
    }
    switch (ch->type) {
        case USOS_VAL_INT32: return (float)ch->val.i;
        case USOS_VAL_BOOL:  return ch->val.b ? 1.0f : 0.0f;
        case USOS_VAL_FLOAT:
        default:             return ch->val.f;
    }
}

static int tier2_recovery_trampoline(float *out_val, void *ctx)
{
    const usos_sensor_entry_t *entry = (const usos_sensor_entry_t *)ctx;
    if (entry == NULL || entry->config == NULL || entry->config->read_fn == NULL) {
        return -1;
    }
    usos_sensor_sample_t sample;
    memset(&sample, 0, sizeof(sample));
    int rc = entry->config->read_fn(entry->config->driver_ctx, &sample);
    if (out_val != NULL && sample.channel_count > 0U) {
        *out_val = channel_to_float(&sample.channels[0]);
    }
    return rc;
}

int usos_wrap_dispatch(const char *symbol_or_id, usos_real_read_fn_t real_fn,
                       void *ctx, float *out_val)
{
    if (real_fn == NULL || out_val == NULL) {
        return -1;
    }

    int idx = resolve_sensor_index(symbol_or_id);
    uint32_t now_ms = usos_pal_tick_ms();

    if (idx >= 0) {
        usos_recovery_bind_retry_fn((uint8_t)idx, real_fn, ctx);
        if (usos_recovery_is_isolated((uint8_t)idx)) {
            return -1;
        }
        float cached = 0.0f;
        uint32_t orig_ts = 0U;
        bool is_stale = false;
        if (usos_registry_should_use_cache((uint8_t)idx, now_ms, &cached,
                                           &orig_ts, &is_stale)) {
            *out_val = cached;
            usos_obs_event_t ev = {
                .timestamp_ms = orig_ts,
                .status_code = 0,
                .latency_us = 0U,
                .value = cached,
                .component_id = (uint8_t)idx,
                .domain = (uint8_t)USOS_OBS_SENSOR,
                .flags = is_stale ? USOS_OBS_FLAG_FROM_CACHE : 0U,
                .channel_idx = 0U
            };
            if (!usos_pal_obs_queue_send(&ev)) {
                usos_resource_monitor_record_drop();
            }
            return 0;
        }
    }

    uint32_t t0_us = usos_pal_tick_us();
    int rc = real_fn(out_val, ctx);
    uint32_t latency_us = usos_pal_tick_us() - t0_us;
    uint32_t done_ms = usos_pal_tick_ms();

    if (idx >= 0) {
        usos_registry_update_sample((uint8_t)idx, *out_val, rc, done_ms);
        usos_obs_event_t ev = {
            .timestamp_ms = done_ms,
            .status_code = rc,
            .latency_us = latency_us,
            .value = *out_val,
            .component_id = (uint8_t)idx,
            .domain = (uint8_t)USOS_OBS_SENSOR,
            .flags = 0U,
            .channel_idx = 0U
        };
        if (!usos_pal_obs_queue_send(&ev)) {
            usos_resource_monitor_record_drop();
        }
    }

    return rc;
}

int usos_adapter_read(const char *sensor_id, usos_sensor_sample_t *out_sample)
{
    if (sensor_id == NULL || out_sample == NULL) {
        return -1;
    }

    int idx = usos_registry_find_by_id(sensor_id);
    if (idx < 0) {
        return -1;
    }

    usos_sensor_entry_t *entry = usos_registry_get((uint8_t)idx);
    if (entry == NULL || entry->config == NULL || entry->config->read_fn == NULL) {
        return -1;
    }

    usos_recovery_bind_retry_fn((uint8_t)idx, tier2_recovery_trampoline, entry);
    if (usos_recovery_is_isolated((uint8_t)idx)) {
        return -1;
    }

    uint32_t now_ms = usos_pal_tick_ms();
    float cached = 0.0f;
    uint32_t orig_ts = 0U;
    bool is_stale = false;
    if (usos_registry_should_use_cache((uint8_t)idx, now_ms, &cached,
                                       &orig_ts, &is_stale)) {
        memset(out_sample, 0, sizeof(*out_sample));
        out_sample->timestamp_ms = orig_ts;
        out_sample->status_code = 0;
        out_sample->channel_count = 1U;
        out_sample->channels[0].type = USOS_VAL_FLOAT;
        out_sample->channels[0].val.f = cached;
        out_sample->channels[0].valid = true;

        usos_obs_event_t ev = {
            .timestamp_ms = orig_ts,
            .status_code = 0,
            .latency_us = 0U,
            .value = cached,
            .component_id = (uint8_t)idx,
            .domain = (uint8_t)USOS_OBS_SENSOR,
            .flags = is_stale ? USOS_OBS_FLAG_FROM_CACHE : 0U,
            .channel_idx = 0U
        };
        if (!usos_pal_obs_queue_send(&ev)) {
            usos_resource_monitor_record_drop();
        }
        return 0;
    }

    memset(out_sample, 0, sizeof(*out_sample));
    uint32_t t0_us = usos_pal_tick_us();
    void *ctx = (entry->config->driver_ctx != NULL) ? entry->config->driver_ctx : (void *)entry->config;
    int rc = entry->config->read_fn(ctx, out_sample);
    uint32_t latency_us = usos_pal_tick_us() - t0_us;
    uint32_t done_ms = usos_pal_tick_ms();

    out_sample->timestamp_ms = done_ms;
    out_sample->status_code = rc;

    uint8_t n_ch = (out_sample->channel_count > 0U && out_sample->channel_count <= USOS_MAX_CHANNELS)
                       ? out_sample->channel_count
                       : 1U;
    float primary_val = channel_to_float(&out_sample->channels[0]);
    usos_registry_update_sample((uint8_t)idx, primary_val, rc, done_ms);

    for (uint8_t ch = 0U; ch < n_ch; ++ch) {
        usos_obs_event_t ev = {
            .timestamp_ms = done_ms,
            .status_code = rc,
            .latency_us = (ch == 0U) ? latency_us : 0U,
            .value = channel_to_float(&out_sample->channels[ch]),
            .component_id = (uint8_t)idx,
            .domain = (uint8_t)USOS_OBS_SENSOR,
            .flags = 0U,
            .channel_idx = ch
        };
        if (!usos_pal_obs_queue_send(&ev)) {
            usos_resource_monitor_record_drop();
        }
    }

    return rc;
}

void usos_adapter_poll_due(uint32_t now_ms)
{
    if (!s_auto_poll_init) {
        memset(s_last_auto_poll_ms, 0, sizeof(s_last_auto_poll_ms));
        s_auto_poll_init = true;
    }

    uint8_t count = usos_registry_count();
    for (uint8_t i = 0U; i < count; ++i) {
        const usos_sensor_entry_t *entry = usos_registry_get(i);
        if (entry == NULL || entry->config == NULL || entry->config->read_fn == NULL) {
            continue;
        }
        uint32_t iv = usos_adaptive_get_interval_ms(i);
        if (iv == 0U) {
            iv = 1000U;
        }
        if (s_last_auto_poll_ms[i] == 0U || (uint32_t)(now_ms - s_last_auto_poll_ms[i]) >= iv) {
            usos_sensor_sample_t sample;
            s_last_auto_poll_ms[i] = now_ms;
            (void)usos_adapter_read(entry->config->id, &sample);
        }
    }
}
