#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-pushbutton",
    .sensors = {
        USOS_SENSOR_PUSHBUTTON("btn_main", .address_or_pin = 26, .required_rate_ms = 100, .adaptive_allowed = false)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
