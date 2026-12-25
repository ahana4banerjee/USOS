#include "usos.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-s12-mpu6050",
    .sensors = {
        USOS_SENSOR_MPU6050("mpu6050_main", .bus_port = 0, .address_or_pin = 0x68, .required_rate_ms = 200, .adaptive_allowed = false)
    }
);

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
