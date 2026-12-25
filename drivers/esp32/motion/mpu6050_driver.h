#ifndef MPU6050_DRIVER_H
#define MPU6050_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t i2c_port;
    uint16_t sda_pin;
    uint16_t scl_pin;
    uint8_t dev_addr;
} mpu6050_config_t;

typedef struct {
    mpu6050_config_t cfg;
    bool initialized;
} mpu6050_dev_t;

typedef struct {
    float accel_ms2[3];
    float gyro_dps[3];
    float temp_c;
} mpu6050_data_t;

int mpu6050_driver_init(mpu6050_dev_t *dev, const mpu6050_config_t *cfg);
int mpu6050_driver_reinit(mpu6050_dev_t *dev);
int mpu6050_driver_read(mpu6050_dev_t *dev, mpu6050_data_t *out_data);

#ifdef __cplusplus
}
#endif

#endif /* MPU6050_DRIVER_H */
