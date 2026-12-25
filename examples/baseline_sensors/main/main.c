#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>

/*
 * Stage 9: Strict Zero-Code Application Integration.
 * The application declares only its hardware sensors via USOS_ADAPTER(...).
 * USOS owns the drivers, auto-initializes, auto-polls, monitors health,
 * runs bounded recovery, adapts intervals, and publishes telemetry.
 */
USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-baseline-01",
    .sensors = {
        USOS_SENSOR_DHT22(
            "dht_main",
            .address_or_pin = 4,
            .min_rate_ms = 2000,
            .max_rate_ms = 10000,
            .adaptive_allowed = true
        ),
        USOS_SENSOR_BMP280(
            "bmp_env",
            .address_or_pin = 0x76,
            .min_rate_ms = 500,
            .max_rate_ms = 5000,
            .adaptive_allowed = true
        ),
        USOS_SENSOR_HCSR04(
            "ultrasonic",
            .address_or_pin = 5,
            .echo_or_aux_pin = 18,
            .required_rate_ms = 500,
            .adaptive_allowed = false
        ),
        USOS_SENSOR_LDR(
            "ldr_light",
            .address_or_pin = 34,
            .min_rate_ms = 1000,
            .max_rate_ms = 10000,
            .adaptive_allowed = true
        )
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
