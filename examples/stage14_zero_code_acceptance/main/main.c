#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"

/* Stage 14 Zero-Code Acceptance Test:
 * Only #include "usos.h" and USOS_ADAPTER(...) — zero driver files,
 * zero manual init calls, and zero manual sensor-read calls in app_main().
 */
USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s14-zero-code",
    .sensors = {
        USOS_SENSOR_DHT22("dht22_acc",   .address_or_pin = 4,  .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_BMP180("bmp180_acc", .bus_port = 0, .address_or_pin = 0x77, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true),
        USOS_SENSOR_LDR("ldr_acc",       .address_or_pin = 34, .min_rate_ms = 1000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_PUSHBUTTON("btn_acc",.address_or_pin = 26, .required_rate_ms = 500, .adaptive_allowed = false)
    }
);

void app_main(void)
{
    /* Business-only application loop: USOS handles init, polling, health, recovery, and adaptive sampling */
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
