#ifndef USOS_PAL_TELEMETRY_H
#define USOS_PAL_TELEMETRY_H

#include "usos_pal_rtos.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the statically allocated asynchronous telemetry task.
 * @return 0 on success, negative on error or if unsupported.
 */
int usos_pal_tel_task_start(usos_task_fn_t fn, void *arg, uint32_t stack_bytes, uint32_t prio);

/**
 * @brief Return telemetry task stack high-water mark in bytes (0 if unavailable).
 */
uint32_t usos_pal_tel_get_stack_hwm(void);

/**
 * @brief Return static RAM bytes owned by the telemetry PAL backend.
 */
uint32_t usos_pal_tel_static_ram_bytes(void);

/**
 * @brief Start underlying network/MQTT telemetry transport asynchronously.
 */
void usos_pal_tel_transport_start(void);

/**
 * @brief Query whether telemetry transport is currently connected.
 */
bool usos_pal_tel_transport_is_connected(void);

/**
 * @brief Non-blocking enqueue/publish of a serialized telemetry payload.
 * @return 0 on success, negative if disconnected or failed.
 */
int usos_pal_tel_transport_publish(const char *topic, const char *payload, size_t len,
                                   int qos, bool retain, void *ctx);

/**
 * @brief Total transport reconnect count since boot.
 */
uint32_t usos_pal_tel_transport_reconnect_count(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_PAL_TELEMETRY_H */
