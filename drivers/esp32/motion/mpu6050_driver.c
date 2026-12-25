#include "mpu6050_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include <stddef.h>

#define MPU6050_REG_PWR_MGMT_1   0x6BU
#define MPU6050_REG_ACCEL_XOUT_H 0x3BU
#define MPU6050_REG_WHO_AM_I     0x75U
#define MPU6050_EXPECTED_ID      0x68U
#define MPU6050_I2C_TIMEOUT_MS   50U
#define MPU6050_GRAVITY_MS2      9.80665f

static int16_t s16_be(const uint8_t *b)
{
    return (int16_t)(((uint16_t)b[0] << 8) | b[1]);
}

static int map_pal_err(int rc)
{
    if (rc == USOS_PAL_OK) { return SENSOR_DRV_OK; }
    if (rc == USOS_PAL_ERR_TIMEOUT) { return SENSOR_DRV_ERR_TIMEOUT; }
    return SENSOR_DRV_ERR_COMM;
}

int mpu6050_driver_init(mpu6050_dev_t *dev, const mpu6050_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (dev->cfg.dev_addr == 0U) {
        dev->cfg.dev_addr = 0x68U;
    }

    int rc = usos_pal_i2c_init(dev->cfg.i2c_port, dev->cfg.sda_pin, dev->cfg.scl_pin, 400000U);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }

    uint8_t who_reg = MPU6050_REG_WHO_AM_I;
    uint8_t who = 0U;
    rc = usos_pal_i2c_tx_rx(dev->cfg.i2c_port, dev->cfg.dev_addr, &who_reg, 1U, &who, 1U, MPU6050_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK || (who & 0x7EU) != (MPU6050_EXPECTED_ID & 0x7EU)) {
        dev->initialized = false;
        return (rc != USOS_PAL_OK) ? map_pal_err(rc) : SENSOR_DRV_ERR_COMM;
    }

    /* Wake up MPU6050 from sleep mode */
    uint8_t wake[2] = { MPU6050_REG_PWR_MGMT_1, 0x00U };
    rc = usos_pal_i2c_tx(dev->cfg.i2c_port, dev->cfg.dev_addr, wake, 2U, MPU6050_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }

    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int mpu6050_driver_reinit(mpu6050_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    (void)usos_pal_bus_recover(USOS_BUS_I2C, dev->cfg.i2c_port);
    dev->initialized = false;
    return mpu6050_driver_init(dev, &dev->cfg);
}

int mpu6050_driver_read(mpu6050_dev_t *dev, mpu6050_data_t *out_data)
{
    if (dev == NULL || out_data == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = mpu6050_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    uint8_t reg = MPU6050_REG_ACCEL_XOUT_H;
    uint8_t raw[14] = {0};
    int rc = usos_pal_i2c_tx_rx(dev->cfg.i2c_port, dev->cfg.dev_addr, &reg, 1U, raw, sizeof(raw), MPU6050_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }

    out_data->accel_ms2[0] = ((float)s16_be(&raw[0]) / 16384.0f) * MPU6050_GRAVITY_MS2;
    out_data->accel_ms2[1] = ((float)s16_be(&raw[2]) / 16384.0f) * MPU6050_GRAVITY_MS2;
    out_data->accel_ms2[2] = ((float)s16_be(&raw[4]) / 16384.0f) * MPU6050_GRAVITY_MS2;
    out_data->temp_c       = ((float)s16_be(&raw[6]) / 340.0f) + 36.53f;
    out_data->gyro_dps[0]  = (float)s16_be(&raw[8])  / 131.0f;
    out_data->gyro_dps[1]  = (float)s16_be(&raw[10]) / 131.0f;
    out_data->gyro_dps[2]  = (float)s16_be(&raw[12]) / 131.0f;

    return SENSOR_DRV_OK;
}
