#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-mfrc522",
    .sensors = {
        USOS_SENSOR_MFRC522("mfrc522_main", .bus_port = 1, .address_or_pin = 5, .echo_or_aux_pin = 22, .required_rate_ms = 500, .adaptive_allowed = false)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
