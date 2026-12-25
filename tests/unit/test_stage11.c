#include "usos.h"
#include "usos_registry.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern void usos_mock_reset(void);
extern uint32_t usos_startup_static_ram(void);
uint32_t usos_startup_static_ram(void) { return 1U; }

int main(void)
{
    usos_mock_reset();

    /* Verify all 15 USOS_SENSOR_* macros expand cleanly and register in bounded 16-slot registry */
    usos_adapter_config_t cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage11-15-sensors",
        .sensors = {
            USOS_SENSOR_DHT22("s_dht22",         .address_or_pin = 4U,    .min_rate_ms = 2000U, .max_rate_ms = 10000U),
            USOS_SENSOR_BMP280("s_bmp280",       .address_or_pin = 0x76U, .min_rate_ms = 500U,  .max_rate_ms = 5000U),
            USOS_SENSOR_HCSR04("s_hcsr04",       .address_or_pin = 5U,    .echo_or_aux_pin = 18U, .required_rate_ms = 500U),
            USOS_SENSOR_LDR("s_ldr",             .address_or_pin = 34U,   .min_rate_ms = 1000U, .max_rate_ms = 10000U),
            USOS_SENSOR_DS18B20("s_ds18b20",     .address_or_pin = 15U,   .min_rate_ms = 1000U, .max_rate_ms = 10000U),
            USOS_SENSOR_BMP180("s_bmp180",       .address_or_pin = 0x77U, .min_rate_ms = 500U,  .max_rate_ms = 5000U),
            USOS_SENSOR_NTC_THERMISTOR("s_ntc",  .address_or_pin = 35U,   .min_rate_ms = 500U,  .max_rate_ms = 5000U),
            USOS_SENSOR_MPU6050("s_mpu6050",     .address_or_pin = 0x68U, .required_rate_ms = 100U),
            USOS_SENSOR_PIR_HCSR501("s_pir",     .address_or_pin = 13U,   .required_rate_ms = 500U),
            USOS_SENSOR_MQ2("s_mq2",             .address_or_pin = 33U,   .min_rate_ms = 500U,  .max_rate_ms = 5000U),
            USOS_SENSOR_HX711("s_hx711",         .address_or_pin = 16U,   .echo_or_aux_pin = 17U, .required_rate_ms = 500U),
            USOS_SENSOR_MFRC522("s_mfrc522",     .address_or_pin = 5U,    .bus_port = 1U, .required_rate_ms = 500U),
            USOS_SENSOR_POTENTIOMETER("s_pot",   .address_or_pin = 32U,   .min_rate_ms = 200U,  .max_rate_ms = 2000U),
            USOS_SENSOR_JOYSTICK("s_joy",        .address_or_pin = 36U,   .echo_or_aux_pin = 39U, .required_rate_ms = 200U),
            USOS_SENSOR_PUSHBUTTON("s_btn",      .address_or_pin = 26U,   .required_rate_ms = 100U)
        }
    };

    assert(usos_registry_init(&cfg) == 0);
    assert(usos_registry_count() == 15U);

    assert(strcmp(usos_registry_sensor_type_str(USOS_SENSOR_DS18B20), "DS18B20") == 0);
    assert(strcmp(usos_registry_sensor_type_str(USOS_SENSOR_BMP180), "BMP180") == 0);
    assert(strcmp(usos_registry_sensor_type_str(USOS_SENSOR_MFRC522), "MFRC522") == 0);
    assert(strcmp(usos_registry_sensor_type_str(USOS_SENSOR_JOYSTICK), "JOYSTICK") == 0);

    assert(usos_registry_get(4U)->config->bus == USOS_BUS_1WIRE);
    assert(usos_registry_get(7U)->config->channel_count == 7U);
    assert(usos_registry_get(13U)->config->channel_count == 3U);

    printf("test_stage11: ALL PASSED (15 sensors registered)\n");
    return 0;
}
