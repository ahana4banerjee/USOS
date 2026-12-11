#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "drivers.h"

/* Single declarative integration boundary */
USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-baseline-01",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main", .address_or_pin = 4,
                          .min_rate_ms = 2000, .max_rate_ms = 10000,
                          .adaptive_allowed = true, .reinit_fn = DHT_Reinit,
                          .wrapped_symbol = "DHT_Read"),
        USOS_SENSOR_BMP280("bmp_env", .bus_port = 0, .address_or_pin = 0x76,
                           .min_rate_ms = 500, .max_rate_ms = 5000,
                           .adaptive_allowed = true, .reinit_fn = BMP280_Reinit,
                           .wrapped_symbol = "BMP280_ReadPressure"),
        USOS_SENSOR_HCSR04("ultrasonic", .address_or_pin = 5,
                           .min_rate_ms = 200, .max_rate_ms = 2000,
                           .adaptive_allowed = false, .required_rate_ms = 500,
                           .reinit_fn = HCSR04_Reinit,
                           .wrapped_symbol = "HCSR04_ReadDistance"),
        USOS_SENSOR_LDR("ldr_light", .address_or_pin = 34,
                        .min_rate_ms = 1000, .max_rate_ms = 10000,
                        .adaptive_allowed = true, .reinit_fn = LDR_Reinit,
                        .wrapped_symbol = "LDR_ReadRaw")
    }
);

void app_main(void)
{
    /* Existing application logic remains unchanged — zero USOS_* API calls */
    float temperature = 0.0f, humidity = 0.0f, pressure = 0.0f, distance = 0.0f, light = 0.0f;

    while (1) {
        int rc_t = DHT_Read(&temperature);
        humidity = DHT_GetLastHumidity();
        int rc_p = BMP280_ReadPressure(&pressure);
        int rc_d = HCSR04_ReadDistance(&distance);
        int rc_l = LDR_ReadRaw(&light);

        printf("App readings -> T=%.1fC H=%.1f%%(rc=%d) P=%.1fhPa(rc=%d) D=%.1fcm(rc=%d) L=%.0f(rc=%d)\n",
               temperature, humidity, rc_t, pressure, rc_p, distance, rc_d, light, rc_l);

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
