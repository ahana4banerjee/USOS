#ifndef USOS_H
#define USOS_H

#include "usos_types.h"
#include "usos_registry.h"
#include "usos_pal_rtos.h"
#include "usos_pal_hw.h"

#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD)
#include "usos_builtin_adapters.h"
#endif

#ifndef USOS_CMAKE_ADAPTER_REGISTERED
#error "USOS requires usos_register_adapter() in CMakeLists.txt so --wrap=app_main and wrapped symbols are linked."
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief External symbol defined by USOS_ADAPTER(...) and consumed by __wrap_app_main.
 */
extern const usos_adapter_config_t __usos_adapter_config;

/**
 * @brief Declarative adapter macro placed once in the application's main translation unit.
 * Expands to a pure compile-time const struct (no GCC constructors).
 */
#define USOS_ADAPTER(...) \
    const usos_adapter_config_t __usos_adapter_config = { __VA_ARGS__ }

#if defined(ESP_PLATFORM) && !defined(USOS_HOST_BUILD)
#define USOS_BUILTIN_BIND(init_cb, read_cb, reinit_cb) \
    .init_fn = (init_cb), .read_fn = (read_cb), .reinit_fn = (reinit_cb),
#define USOS_BUILTIN_BIND_RST(init_cb, read_cb, reinit_cb, rst_cb) \
    .init_fn = (init_cb), .read_fn = (read_cb), .reinit_fn = (reinit_cb), .hw_reset_fn = (rst_cb),
#else
#define USOS_BUILTIN_BIND(init_cb, read_cb, reinit_cb)
#define USOS_BUILTIN_BIND_RST(init_cb, read_cb, reinit_cb, rst_cb)
#endif

/* Convenience sensor descriptor macros (pass-through by default: cache_enabled = false).
 * On ESP-IDF builds, bundled USOS drivers are auto-bound for zero-code integration. */
#define USOS_SENSOR_DHT22(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_DHT22, \
      .category = USOS_CAT_ENVIRONMENTAL, \
      .capabilities = (USOS_CAP_TEMPERATURE | USOS_CAP_HUMIDITY), \
      .bus = USOS_BUS_GPIO, .valid_min = -40.0f, .valid_max = 80.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "temperature", .unit = "C", .type = USOS_VAL_FLOAT, .valid_min = -40.0f, .valid_max = 80.0f }, \
          { .name = "humidity",    .unit = "%", .type = USOS_VAL_FLOAT, .valid_min = 0.0f,   .valid_max = 100.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_dht22_init, usos_builtin_dht22_read, usos_builtin_dht22_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_BMP280(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_BMP280, \
      .category = USOS_CAT_ENVIRONMENTAL, \
      .capabilities = (USOS_CAP_PRESSURE | USOS_CAP_TEMPERATURE), \
      .bus = USOS_BUS_I2C, .valid_min = 300.0f, .valid_max = 1100.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "pressure",    .unit = "hPa", .type = USOS_VAL_FLOAT, .valid_min = 300.0f, .valid_max = 1100.0f }, \
          { .name = "temperature", .unit = "C",   .type = USOS_VAL_FLOAT, .valid_min = -40.0f, .valid_max = 85.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_bmp280_init, usos_builtin_bmp280_read, usos_builtin_bmp280_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_HCSR04(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_HCSR04, \
      .category = USOS_CAT_DISTANCE_PROXIMITY, \
      .capabilities = USOS_CAP_DISTANCE, \
      .bus = USOS_BUS_GPIO, .valid_min = 2.0f, .valid_max = 400.0f, \
      .channel_count = 1U, \
      .channels = { \
          { .name = "distance", .unit = "cm", .type = USOS_VAL_FLOAT, .valid_min = 2.0f, .valid_max = 400.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_hcsr04_init, usos_builtin_hcsr04_read, usos_builtin_hcsr04_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_LDR(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_LDR, \
      .category = USOS_CAT_LIGHT_OPTICAL, \
      .capabilities = USOS_CAP_ANALOG, \
      .bus = USOS_BUS_ADC, .valid_min = 0.0f, .valid_max = 4095.0f, \
      .channel_count = 1U, \
      .channels = { \
          { .name = "adc_raw", .unit = "ADC", .type = USOS_VAL_FLOAT, .valid_min = 0.0f, .valid_max = 4095.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_ldr_init, usos_builtin_ldr_read, usos_builtin_ldr_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_MPU6050(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_MPU6050, \
      .category = USOS_CAT_MOTION_INERTIAL, \
      .capabilities = (USOS_CAP_ACCEL | USOS_CAP_GYRO | USOS_CAP_TEMPERATURE), \
      .bus = USOS_BUS_I2C, .valid_min = -160.0f, .valid_max = 160.0f, \
      .channel_count = 7U, \
      .channels = { \
          { .name = "accel_x", .unit = "m/s2", .type = USOS_VAL_FLOAT, .valid_min = -160.0f,  .valid_max = 160.0f }, \
          { .name = "accel_y", .unit = "m/s2", .type = USOS_VAL_FLOAT, .valid_min = -160.0f,  .valid_max = 160.0f }, \
          { .name = "accel_z", .unit = "m/s2", .type = USOS_VAL_FLOAT, .valid_min = -160.0f,  .valid_max = 160.0f }, \
          { .name = "gyro_x",  .unit = "dps",  .type = USOS_VAL_FLOAT, .valid_min = -2000.0f, .valid_max = 2000.0f }, \
          { .name = "gyro_y",  .unit = "dps",  .type = USOS_VAL_FLOAT, .valid_min = -2000.0f, .valid_max = 2000.0f }, \
          { .name = "gyro_z",  .unit = "dps",  .type = USOS_VAL_FLOAT, .valid_min = -2000.0f, .valid_max = 2000.0f }, \
          { .name = "temp",    .unit = "C",    .type = USOS_VAL_FLOAT, .valid_min = -40.0f,   .valid_max = 85.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_mpu6050_init, usos_builtin_mpu6050_read, usos_builtin_mpu6050_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_DS18B20(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_DS18B20, \
      .category = USOS_CAT_ENVIRONMENTAL, \
      .capabilities = USOS_CAP_TEMPERATURE, \
      .bus = USOS_BUS_1WIRE, .valid_min = -55.0f, .valid_max = 125.0f, \
      .channel_count = 1U, \
      .channels = { \
          { .name = "temperature", .unit = "C", .type = USOS_VAL_FLOAT, .valid_min = -55.0f, .valid_max = 125.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_ds18b20_init, usos_builtin_ds18b20_read, usos_builtin_ds18b20_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_BMP180(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_BMP180, \
      .category = USOS_CAT_ENVIRONMENTAL, \
      .capabilities = (USOS_CAP_PRESSURE | USOS_CAP_TEMPERATURE), \
      .bus = USOS_BUS_I2C, .valid_min = 300.0f, .valid_max = 1100.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "pressure",    .unit = "hPa", .type = USOS_VAL_FLOAT, .valid_min = 300.0f, .valid_max = 1100.0f }, \
          { .name = "temperature", .unit = "C",   .type = USOS_VAL_FLOAT, .valid_min = -40.0f, .valid_max = 85.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_bmp180_init, usos_builtin_bmp180_read, usos_builtin_bmp180_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_NTC_THERMISTOR(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_NTC_THERMISTOR, \
      .category = USOS_CAT_ENVIRONMENTAL, \
      .capabilities = (USOS_CAP_TEMPERATURE | USOS_CAP_ANALOG), \
      .bus = USOS_BUS_ADC, .valid_min = -55.0f, .valid_max = 150.0f, \
      .channel_count = 1U, \
      .channels = { \
          { .name = "temperature", .unit = "C", .type = USOS_VAL_FLOAT, .valid_min = -55.0f, .valid_max = 150.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_ntc_init, usos_builtin_ntc_read, usos_builtin_ntc_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_PIR_HCSR501(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_PIR_HCSR501, \
      .category = USOS_CAT_DISTANCE_PROXIMITY, \
      .capabilities = USOS_CAP_DIGITAL, \
      .bus = USOS_BUS_GPIO, .valid_min = 0.0f, .valid_max = 1.0f, \
      .channel_count = 1U, \
      .channels = { \
          { .name = "motion", .unit = "bool", .type = USOS_VAL_BOOL, .valid_min = 0.0f, .valid_max = 1.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_pir_init, usos_builtin_pir_read, usos_builtin_pir_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_MQ2(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_MQ2, \
      .category = USOS_CAT_GAS_AIR_QUALITY, \
      .capabilities = (USOS_CAP_GAS | USOS_CAP_ANALOG), \
      .bus = USOS_BUS_ADC, .valid_min = 0.0f, .valid_max = 4095.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "adc_raw", .unit = "ADC", .type = USOS_VAL_INT32, .valid_min = 0.0f, .valid_max = 4095.0f }, \
          { .name = "voltage", .unit = "V",   .type = USOS_VAL_FLOAT, .valid_min = 0.0f, .valid_max = 3.35f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_mq2_init, usos_builtin_mq2_read, usos_builtin_mq2_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_HX711(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_HX711, \
      .category = USOS_CAT_LOAD_FORCE, \
      .capabilities = USOS_CAP_LOAD, \
      .bus = USOS_BUS_GPIO, .valid_min = -8388608.0f, .valid_max = 8388607.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "raw_counts", .unit = "counts", .type = USOS_VAL_INT32, .valid_min = -8388608.0f, .valid_max = 8388607.0f }, \
          { .name = "weight",     .unit = "g",      .type = USOS_VAL_FLOAT, .valid_min = -50000.0f,  .valid_max = 50000.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_hx711_init, usos_builtin_hx711_read, usos_builtin_hx711_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_MFRC522(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_MFRC522, \
      .category = USOS_CAT_ID_COMM, \
      .capabilities = USOS_CAP_RFID, \
      .bus = USOS_BUS_SPI, .valid_min = 0.0f, .valid_max = 1.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "card_present", .unit = "bool", .type = USOS_VAL_BOOL,  .valid_min = 0.0f,           .valid_max = 1.0f }, \
          { .name = "uid",          .unit = "uid",  .type = USOS_VAL_INT32, .valid_min = -2147483648.0f, .valid_max = 2147483647.0f } \
      }, \
      USOS_BUILTIN_BIND_RST(usos_builtin_mfrc522_init, usos_builtin_mfrc522_read, usos_builtin_mfrc522_reinit, usos_builtin_mfrc522_hw_reset) \
      __VA_ARGS__ }

#define USOS_SENSOR_POTENTIOMETER(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_POTENTIOMETER, \
      .category = USOS_CAT_ANALOG_DIGITAL_IO, \
      .capabilities = USOS_CAP_ANALOG, \
      .bus = USOS_BUS_ADC, .valid_min = 0.0f, .valid_max = 4095.0f, \
      .channel_count = 2U, \
      .channels = { \
          { .name = "adc_raw", .unit = "ADC", .type = USOS_VAL_INT32, .valid_min = 0.0f, .valid_max = 4095.0f }, \
          { .name = "percent", .unit = "%",   .type = USOS_VAL_FLOAT, .valid_min = 0.0f, .valid_max = 100.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_pot_init, usos_builtin_pot_read, usos_builtin_pot_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_JOYSTICK(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_JOYSTICK, \
      .category = USOS_CAT_ANALOG_DIGITAL_IO, \
      .capabilities = (USOS_CAP_ANALOG | USOS_CAP_DIGITAL), \
      .bus = USOS_BUS_ADC, .valid_min = 0.0f, .valid_max = 4095.0f, \
      .channel_count = 3U, \
      .channels = { \
          { .name = "x_axis", .unit = "ADC",  .type = USOS_VAL_INT32, .valid_min = 0.0f, .valid_max = 4095.0f }, \
          { .name = "y_axis", .unit = "ADC",  .type = USOS_VAL_INT32, .valid_min = 0.0f, .valid_max = 4095.0f }, \
          { .name = "button", .unit = "bool", .type = USOS_VAL_BOOL,  .valid_min = 0.0f, .valid_max = 1.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_joystick_init, usos_builtin_joystick_read, usos_builtin_joystick_reinit) \
      __VA_ARGS__ }

#define USOS_SENSOR_PUSHBUTTON(sensor_id, ...) \
    { .id = (sensor_id), .type = USOS_SENSOR_PUSHBUTTON, \
      .category = USOS_CAT_ANALOG_DIGITAL_IO, \
      .capabilities = USOS_CAP_DIGITAL, \
      .bus = USOS_BUS_GPIO, .valid_min = 0.0f, .valid_max = 1.0f, \
      .channel_count = 1U, \
      .channels = { \
          { .name = "pressed", .unit = "bool", .type = USOS_VAL_BOOL, .valid_min = 0.0f, .valid_max = 1.0f } \
      }, \
      USOS_BUILTIN_BIND(usos_builtin_pushbutton_init, usos_builtin_pushbutton_read, usos_builtin_pushbutton_reinit) \
      __VA_ARGS__ }

/**
 * @brief Tier-1 generic wrapper dispatch used by --wrap trampolines.
 */
typedef int (*usos_real_read_fn_t)(float *out_val, void *ctx);

int usos_wrap_dispatch(const char *symbol_or_id, usos_real_read_fn_t real_fn,
                       void *ctx, float *out_val);

/**
 * @brief Tier-2 explicit instance-based multi-channel adapter dispatch.
 */
int usos_adapter_read(const char *sensor_id, usos_sensor_sample_t *out_sample);

#ifdef __cplusplus
}
#endif

#endif /* USOS_H */
