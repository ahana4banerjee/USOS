#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-potentiometer",
    .sensors = {
        USOS_SENSOR_POTENTIOMETER("pot_main", .address_or_pin = 32, .min_rate_ms = 200, .max_rate_ms = 2000, .adaptive_allowed = true)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
