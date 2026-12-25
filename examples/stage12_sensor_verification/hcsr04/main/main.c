#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-hcsr04",
    .sensors = {
        USOS_SENSOR_HCSR04("hcsr04_main", .address_or_pin = 5, .echo_or_aux_pin = 18, .required_rate_ms = 500, .adaptive_allowed = false)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
