#ifndef USOS_TELEMETRY_H
#define USOS_TELEMETRY_H

#include "usos_types.h"
#include "usos_reliability_types.h"
#include "usos_recovery_types.h"
#include "usos_adaptive_types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef USOS_ENABLE_TELEMETRY
#ifdef CONFIG_USOS_ENABLE_TELEMETRY
#define USOS_ENABLE_TELEMETRY CONFIG_USOS_ENABLE_TELEMETRY
#else
#define USOS_ENABLE_TELEMETRY 1
#endif
#endif

#ifndef USOS_TEL_QUEUE_LEN
#ifdef CONFIG_USOS_TEL_QUEUE_LEN
#define USOS_TEL_QUEUE_LEN CONFIG_USOS_TEL_QUEUE_LEN
#else
#define USOS_TEL_QUEUE_LEN 32
#endif
#endif

#ifndef USOS_TEL_JSON_BUF_SIZE
#ifdef CONFIG_USOS_TEL_JSON_BUF_SIZE
#define USOS_TEL_JSON_BUF_SIZE CONFIG_USOS_TEL_JSON_BUF_SIZE
#else
#define USOS_TEL_JSON_BUF_SIZE 1536
#endif
#endif

#ifndef USOS_TEL_PUBLISH_PERIOD_MS
#ifdef CONFIG_USOS_TEL_PUBLISH_PERIOD_MS
#define USOS_TEL_PUBLISH_PERIOD_MS CONFIG_USOS_TEL_PUBLISH_PERIOD_MS
#else
#define USOS_TEL_PUBLISH_PERIOD_MS 2000
#endif
#endif

#ifndef USOS_TEL_TASK_STACK_SIZE
#ifdef CONFIG_USOS_TEL_TASK_STACK_SIZE
#define USOS_TEL_TASK_STACK_SIZE CONFIG_USOS_TEL_TASK_STACK_SIZE
#else
#define USOS_TEL_TASK_STACK_SIZE 4096
#endif
#endif

#ifndef USOS_TEL_TASK_PRIORITY
#ifdef CONFIG_USOS_TEL_TASK_PRIORITY
#define USOS_TEL_TASK_PRIORITY CONFIG_USOS_TEL_TASK_PRIORITY
#else
#define USOS_TEL_TASK_PRIORITY 2
#endif
#endif

#ifndef USOS_FW_VERSION
#ifdef CONFIG_USOS_FW_VERSION
#define USOS_FW_VERSION CONFIG_USOS_FW_VERSION
#else
#define USOS_FW_VERSION "0.7.0"
#endif
#endif

typedef enum {
    USOS_TEL_PRIO_PERIODIC = 0,
    USOS_TEL_PRIO_CRITICAL = 1
} usos_tel_priority_t;

typedef enum {
    USOS_TEL_EV_DEVICE_META = 0,
    USOS_TEL_EV_SENSOR_SNAPSHOT,
    USOS_TEL_EV_HEALTH_SNAPSHOT,
    USOS_TEL_EV_HEALTH_TRANSITION,
    USOS_TEL_EV_RUNTIME_SNAPSHOT,
    USOS_TEL_EV_FAULT,
    USOS_TEL_EV_RECOVERY,
    USOS_TEL_EV_ADAPTIVE
} usos_tel_event_type_t;

typedef struct {
    float value;
    int32_t status_code;
    uint32_t latency_us;
    uint32_t interval_ms;
    uint32_t success_reads;
    uint32_t error_reads;
    uint32_t timeout_count;
    uint32_t cache_hits;
    uint32_t cache_misses;
    uint8_t health_score;
    uint8_t health_state;
    bool comm_ok;
} usos_tel_sensor_payload_t;

typedef struct {
    uint8_t score;
    uint8_t state;
    uint8_t degraded_components;
    uint8_t faulted_components;
    usos_health_factors_t factors;
    uint8_t comp_scores[USOS_MAX_SENSORS];
    uint8_t comp_states[USOS_MAX_SENSORS];
    uint32_t comp_faults[USOS_MAX_SENSORS];
    uint8_t comp_count;
} usos_tel_health_payload_t;

typedef struct {
    uint8_t prev_state;
    uint8_t new_state;
    uint8_t score;
} usos_tel_health_trans_payload_t;

typedef struct {
    uint32_t uptime_ms;
    uint16_t task_count;
    uint16_t cpu_permille;
    uint32_t free_heap_bytes;
    uint32_t min_free_heap_bytes;
    uint32_t usos_static_ram_bytes;
    uint32_t obs_queue_depth;
    uint32_t obs_queue_peak;
    uint32_t obs_queue_drops;
    uint8_t tracked_count;
    usos_task_info_t tasks[USOS_MAX_TRACKED_TASKS];
} usos_tel_runtime_payload_t;

typedef struct {
    uint8_t state;
    uint8_t tier;
    uint8_t fault_type;
    uint8_t attempt;
    bool isolated;
    char result[20];
} usos_tel_recovery_payload_t;

typedef struct {
    uint32_t seq;
    uint32_t timestamp_ms;
    uint8_t type;         /**< usos_tel_event_type_t */
    uint8_t priority;     /**< usos_tel_priority_t */
    uint8_t component_id; /**< Sensor index or USOS_SYSTEM_COMPONENT_ID */
    uint8_t reserved;
    union {
        usos_tel_sensor_payload_t sensor;
        usos_tel_health_payload_t health;
        usos_tel_health_trans_payload_t health_trans;
        usos_tel_runtime_payload_t runtime;
        usos_fault_event_t fault;
        usos_tel_recovery_payload_t recovery;
        usos_adaptive_trace_event_t adaptive;
    } data;
} usos_tel_event_t;

typedef struct {
    uint32_t queue_depth;
    uint32_t queue_capacity;
    uint32_t queue_high_water;
    uint32_t events_enqueued;
    uint32_t batches_published;
    uint32_t publish_failures;
    uint32_t periodic_coalesced;
    uint32_t periodic_dropped;
    uint32_t critical_dropped;
    uint32_t reconnect_count;
    uint32_t tel_task_stack_hwm_bytes;
    bool mqtt_connected;
} usos_tel_stats_t;

typedef struct {
    bool (*is_connected)(void *ctx);
    int (*publish)(const char *topic, const char *payload, size_t len,
                   int qos, bool retain, void *ctx);
    void *ctx;
} usos_tel_transport_t;

/**
 * @brief Initialize telemetry queue, cursors, and optional transport override.
 * Never blocks or fails USOS startup even if network/MQTT is unavailable.
 */
void usos_telemetry_init(const usos_tel_transport_t *transport_override);

/**
 * @brief Start background telemetry/MQTT task (ESP-IDF builds only; no-op on host).
 */
void usos_telemetry_start(void);

/**
 * @brief Periodic telemetry collector tick (safe to call from usos_observation_tick).
 * Non-blocking: collects snapshots and drains fault/adaptive cursors into bounded queue.
 */
void usos_telemetry_tick(uint32_t now_ms);

/**
 * @brief Push a pre-built telemetry event into the bounded priority queue.
 */
bool usos_telemetry_push_event(const usos_tel_event_t *ev);

/**
 * @brief Serialize and publish queued events up to max_batches via active transport.
 * @return Number of batches published.
 */
uint32_t usos_telemetry_flush_step(uint32_t max_batches);

/**
 * @brief Retrieve telemetry queue and MQTT statistics.
 */
void usos_telemetry_get_stats(usos_tel_stats_t *out_stats);

/**
 * @brief Return static RAM bytes owned by the telemetry subsystem.
 */
uint32_t usos_telemetry_static_ram(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_TELEMETRY_H */
