#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_registry.h"
#include "usos_observation.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-usos-complete-demo",
    .sensors = {
        USOS_SENSOR_DHT22("dht22_main",         .address_or_pin = 4,  .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_BMP180("bmp180_main",       .bus_port = 0, .address_or_pin = 0x77, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true),
        USOS_SENSOR_MPU6050("mpu6050_main",     .bus_port = 0, .address_or_pin = 0x68, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_HCSR04("hcsr04_main",       .address_or_pin = 16, .echo_or_aux_pin = 17, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_PIR_HCSR501("pir_main",     .address_or_pin = 13, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_LDR("ldr_main",             .address_or_pin = 34, .min_rate_ms = 1000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_NTC_THERMISTOR("ntc_main",  .address_or_pin = 35, .min_rate_ms = 500,  .max_rate_ms = 5000,  .adaptive_allowed = true),
        USOS_SENSOR_MQ2("mq2_main",             .address_or_pin = 33, .min_rate_ms = 500,  .max_rate_ms = 5000,  .adaptive_allowed = true),
        USOS_SENSOR_POTENTIOMETER("pot_main",   .address_or_pin = 32, .min_rate_ms = 200,  .max_rate_ms = 2000,  .adaptive_allowed = true),
        USOS_SENSOR_JOYSTICK("joy_main",        .address_or_pin = 36, .echo_or_aux_pin = 39, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_MFRC522("mfrc522_main",     .bus_port = 1, .address_or_pin = 5, .echo_or_aux_pin = 14, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("btn_main",      .address_or_pin = 26, .required_rate_ms = 500, .adaptive_allowed = false)
    }
);

static void print_sensor_values(void)
{
    uint8_t n = usos_registry_count();
    printf("\n=== USOS SENSOR VALUES (%u SENSORS) ===\n", (unsigned)n);
    for (uint8_t i = 0U; i < n; ++i) {
        const usos_sensor_entry_t *e = usos_registry_get(i);
        const usos_sensor_stats_t *st = usos_observation_get_sensor(i);
        if (e == NULL || e->config == NULL || st == NULL) { continue; }
        printf("  [%2u] %-14s (%-14s):",
               (unsigned)i, e->config->id, usos_registry_sensor_type_str(e->config->type));
        for (uint8_t c = 0U; c < e->config->channel_count && c < USOS_MAX_CHANNELS; ++c) {
            const char *cname = (e->config->channels[c].name != NULL) ? e->config->channels[c].name : "ch";
            const char *u = (e->config->channels[c].unit != NULL) ? e->config->channels[c].unit : "";
            printf(" %s=%.2f%s", cname, st->channels[c].last_value, u);
        }
        printf("\n");
    }
}

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        print_sensor_values();
    }
}
