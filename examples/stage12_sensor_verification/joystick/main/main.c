#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-joystick",
    .sensors = {
        USOS_SENSOR_JOYSTICK("joy_main", .address_or_pin = 32, .echo_or_aux_pin = 33, .required_rate_ms = 200, .adaptive_allowed = false)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
