#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-dht22",
    .sensors = {
        USOS_SENSOR_DHT22("dht22_main", .address_or_pin = 4, .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
