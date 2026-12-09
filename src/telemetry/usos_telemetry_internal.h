#ifndef USOS_TELEMETRY_INTERNAL_H
#define USOS_TELEMETRY_INTERNAL_H

#include "usos_telemetry.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Bounded queue API */
void usos_tel_queue_init(void);
bool usos_tel_queue_push(const usos_tel_event_t *ev);
bool usos_tel_queue_peek(usos_tel_event_t *out_ev);
bool usos_tel_queue_pop(usos_tel_event_t *out_ev);
bool usos_tel_queue_pop_matching(uint8_t type, usos_tel_event_t *out_ev);
uint32_t usos_tel_queue_depth(void);
void usos_tel_queue_fill_stats(usos_tel_stats_t *stats);
uint32_t usos_tel_queue_static_ram(void);

/* Bounded JSON serializer API */
size_t usos_tel_serialize_register(char *buf, size_t buf_sz, uint32_t uptime_ms);
size_t usos_tel_serialize_status(char *buf, size_t buf_sz, bool online, uint32_t ts_ms);
size_t usos_tel_serialize_sensors_batch(char *buf, size_t buf_sz,
                                        const usos_tel_event_t *events, size_t count);
size_t usos_tel_serialize_health(char *buf, size_t buf_sz, const usos_tel_event_t *ev);
size_t usos_tel_serialize_runtime(char *buf, size_t buf_sz,
                                  const usos_tel_event_t *ev,
                                  const usos_tel_stats_t *tel_stats);
size_t usos_tel_serialize_events_batch(char *buf, size_t buf_sz,
                                       const usos_tel_event_t *events, size_t count);

/* MQTT / Transport client API */
void usos_mqtt_client_start(void);
bool usos_mqtt_client_is_connected(void);
int usos_mqtt_client_publish(const char *topic, const char *payload, size_t len,
                             int qos, bool retain, void *ctx);
uint32_t usos_mqtt_client_reconnect_count(void);
uint32_t usos_mqtt_client_static_ram(void);

#endif /* USOS_TELEMETRY_INTERNAL_H */
