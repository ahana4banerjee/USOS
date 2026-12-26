#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_health_engine.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s13-cfg-f-16",
    .sensors = {
        USOS_SENSOR_DHT22("s01_dht22",         .address_or_pin = 4,  .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_BMP180("s02_bmp180",       .bus_port = 0, .address_or_pin = 0x77, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true),
        USOS_SENSOR_MPU6050("s03_mpu6050",     .bus_port = 0, .address_or_pin = 0x68, .required_rate_ms = 200, .adaptive_allowed = false),
        USOS_SENSOR_HCSR04("s04_hcsr04",       .address_or_pin = 5,  .echo_or_aux_pin = 18, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_PIR_HCSR501("s05_pir",     .address_or_pin = 13, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_POTENTIOMETER("s06_pot",   .address_or_pin = 32, .min_rate_ms = 200,  .max_rate_ms = 2000,  .adaptive_allowed = true),
        USOS_SENSOR_MQ2("s07_mq2",             .address_or_pin = 33, .min_rate_ms = 500,  .max_rate_ms = 5000,  .adaptive_allowed = true),
        USOS_SENSOR_LDR("s08_ldr",             .address_or_pin = 34, .min_rate_ms = 1000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_NTC_THERMISTOR("s09_ntc",  .address_or_pin = 35, .min_rate_ms = 500,  .max_rate_ms = 5000,  .adaptive_allowed = true),
        USOS_SENSOR_PUSHBUTTON("s10_btn1",     .address_or_pin = 26, .required_rate_ms = 100, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("s11_btn2",     .address_or_pin = 27, .required_rate_ms = 100, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("s12_btn3",     .address_or_pin = 14, .required_rate_ms = 100, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("s13_btn4",     .address_or_pin = 16, .required_rate_ms = 100, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("s14_btn5",     .address_or_pin = 17, .required_rate_ms = 100, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("s15_btn6",     .address_or_pin = 19, .required_rate_ms = 100, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("s16_btn7",     .address_or_pin = 23, .required_rate_ms = 100, .adaptive_allowed = false)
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
        print_snapshot("STAGE13-F");
    }
}
