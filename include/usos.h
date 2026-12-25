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
#else
#define USOS_BUILTIN_BIND(init_cb, read_cb, reinit_cb)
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
      .bus = USOS_BUS_I2C, .valid_min = -16.0f, .valid_max = 16.0f, \
      .channel_count = 7U, \
      .channels = { \
          { .name = "accel_x", .unit = "g",   .type = USOS_VAL_FLOAT, .valid_min = -16.0f,   .valid_max = 16.0f }, \
          { .name = "accel_y", .unit = "g",   .type = USOS_VAL_FLOAT, .valid_min = -16.0f,   .valid_max = 16.0f }, \
          { .name = "accel_z", .unit = "g",   .type = USOS_VAL_FLOAT, .valid_min = -16.0f,   .valid_max = 16.0f }, \
          { .name = "gyro_x",  .unit = "dps", .type = USOS_VAL_FLOAT, .valid_min = -2000.0f, .valid_max = 2000.0f }, \
          { .name = "gyro_y",  .unit = "dps", .type = USOS_VAL_FLOAT, .valid_min = -2000.0f, .valid_max = 2000.0f }, \
          { .name = "gyro_z",  .unit = "dps", .type = USOS_VAL_FLOAT, .valid_min = -2000.0f, .valid_max = 2000.0f }, \
          { .name = "temp",    .unit = "C",   .type = USOS_VAL_FLOAT, .valid_min = -40.0f,   .valid_max = 85.0f } \
      }, \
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
