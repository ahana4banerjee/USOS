#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-ds18b20",
    .sensors = {
        USOS_SENSOR_DS18B20(
            "ds18b20_main",
            .address_or_pin = 15,
            .min_rate_ms = 1000,
            .max_rate_ms = 5000,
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
