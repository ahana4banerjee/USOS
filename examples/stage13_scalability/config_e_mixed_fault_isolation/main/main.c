#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_health_engine.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s13-cfg-e-iso",
    .sensors = {
        USOS_SENSOR_DHT22("dht22_ok",        .address_or_pin = 4,  .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_BMP180("bmp180_ok",      .bus_port = 0, .address_or_pin = 0x77, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true),
        USOS_SENSOR_MPU6050("mpu6050_ok",    .bus_port = 0, .address_or_pin = 0x68, .required_rate_ms = 200, .adaptive_allowed = false),
        USOS_SENSOR_HCSR04("hcsr04_ok",      .address_or_pin = 5,  .echo_or_aux_pin = 18, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_LDR("ldr_ok",            .address_or_pin = 34, .min_rate_ms = 1000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_PUSHBUTTON("btn_ok",     .address_or_pin = 26, .required_rate_ms = 100, .adaptive_allowed = false),
        /* Intentionally unwired to verify isolated fault -> recovery -> ISOLATED without impacting healthy sensors */
        USOS_SENSOR_BMP280("bmp280_fault",   .bus_port = 0, .address_or_pin = 0x76, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true)
    }
);

static void print_snapshot(const char *tag)
{
    uint8_t n = usos_registry_count();
    printf("\n=== [%s] SENSORS (%u) ===\n", tag, (unsigned)n);
    for (uint8_t i = 0U; i < n; ++i) {
        const usos_sensor_entry_t *e = usos_registry_get(i);
        const usos_sensor_stats_t *st = usos_observation_get_sensor(i);
        const usos_component_health_t *ch = usos_health_engine_get_component(i);
        if (e == NULL || e->config == NULL || st == NULL || ch == NULL) { continue; }
        printf("  [%2u] %-14s (%-14s) | %-8s | reads=%-4lu err=%-3lu |",
               (unsigned)i, e->config->id, usos_registry_sensor_type_str(e->config->type),
               usos_health_state_str(ch->state), (unsigned long)st->total_reads, (unsigned long)st->error_reads);
        for (uint8_t c = 0U; c < e->config->channel_count && c < USOS_MAX_CHANNELS; ++c) {
            const char *u = (e->config->channels[c].unit != NULL) ? e->config->channels[c].unit : "";
            printf(" ch%u=%.2f%s(%s)", (unsigned)c, st->channels[c].last_value, u,
                   st->channels[c].valid ? "ok" : "inv");
        }
        printf("\n");
    }
    const usos_system_health_t *sys = usos_health_engine_get_system();
    const usos_runtime_stats_t *rt = usos_observation_get_runtime();
    const usos_resource_stats_t *res = usos_observation_get_resource();
    if (sys != NULL && rt != NULL && res != NULL) {
        printf("--- [HEALTH] overall=%u(%s) deg=%u flt=%u | tasks=%u cpu=%.1f%% heap=%luB drops=%lu ---\n",
               (unsigned)sys->score, usos_health_state_str(sys->state),
               (unsigned)sys->degraded_components, (unsigned)sys->faulted_components,
               (unsigned)rt->task_count, (double)rt->total_cpu_permille / 10.0,
               (unsigned long)rt->free_heap_bytes, (unsigned long)res->obs_queue_drops);
    }
}

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        print_snapshot("STAGE13-E");
    }
}
