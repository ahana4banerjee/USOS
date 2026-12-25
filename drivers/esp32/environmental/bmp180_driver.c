#include "bmp180_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include "usos_pal_rtos.h"
#include <stddef.h>

#define BMP180_REG_CALIB_START 0xAAU
#define BMP180_REG_CHIP_ID     0xD0U
#define BMP180_REG_CTRL_MEAS   0xF4U
#define BMP180_REG_OUT_MSB     0xF6U
#define BMP180_CMD_TEMP        0x2EU
#define BMP180_CMD_PRESS_BASE  0x34U
#define BMP180_EXPECTED_ID     0x55U
#define BMP180_I2C_TIMEOUT_MS  50U

static int16_t s16_be(const uint8_t *b)
{
    return (int16_t)(((uint16_t)b[0] << 8) | b[1]);
}

static uint16_t u16_be(const uint8_t *b)
{
    return (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
}

static int map_pal_err(int rc)
{
    if (rc == USOS_PAL_OK) { return SENSOR_DRV_OK; }
    if (rc == USOS_PAL_ERR_TIMEOUT) { return SENSOR_DRV_ERR_TIMEOUT; }
    return SENSOR_DRV_ERR_COMM;
}

int bmp180_driver_init(bmp180_dev_t *dev, const bmp180_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (dev->cfg.dev_addr == 0U) {
        dev->cfg.dev_addr = 0x77U;
    }
    if (dev->cfg.oss > 3U) {
        dev->cfg.oss = 0U;
    }

    int rc = usos_pal_i2c_init(dev->cfg.i2c_port, dev->cfg.sda_pin, dev->cfg.scl_pin, 100000U);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }

    uint8_t reg = BMP180_REG_CHIP_ID;
    uint8_t chip_id = 0U;
    rc = usos_pal_i2c_tx_rx(dev->cfg.i2c_port, dev->cfg.dev_addr, &reg, 1U, &chip_id, 1U, BMP180_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK || chip_id != BMP180_EXPECTED_ID) {
        dev->initialized = false;
        return (rc != USOS_PAL_OK) ? map_pal_err(rc) : SENSOR_DRV_ERR_COMM;
    }

    uint8_t cal_reg = BMP180_REG_CALIB_START;
    uint8_t cal[22] = {0};
    rc = usos_pal_i2c_tx_rx(dev->cfg.i2c_port, dev->cfg.dev_addr, &cal_reg, 1U, cal, sizeof(cal), BMP180_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }

    dev->cal.ac1 = s16_be(&cal[0]);
    dev->cal.ac2 = s16_be(&cal[2]);
    dev->cal.ac3 = s16_be(&cal[4]);
    dev->cal.ac4 = u16_be(&cal[6]);
    dev->cal.ac5 = u16_be(&cal[8]);
    dev->cal.ac6 = u16_be(&cal[10]);
    dev->cal.b1  = s16_be(&cal[12]);
    dev->cal.b2  = s16_be(&cal[14]);
    dev->cal.mb  = s16_be(&cal[16]);
    dev->cal.mc  = s16_be(&cal[18]);
    dev->cal.md  = s16_be(&cal[20]);

    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int bmp180_driver_reinit(bmp180_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    (void)usos_pal_bus_recover(USOS_BUS_I2C, dev->cfg.i2c_port);
    dev->initialized = false;
    return bmp180_driver_init(dev, &dev->cfg);
}

int bmp180_driver_read(bmp180_dev_t *dev, float *out_pressure_hpa, float *out_temp_c)
{
    if (dev == NULL || out_pressure_hpa == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = bmp180_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    uint8_t cmd_t[2] = { BMP180_REG_CTRL_MEAS, BMP180_CMD_TEMP };
    int rc = usos_pal_i2c_tx(dev->cfg.i2c_port, dev->cfg.dev_addr, cmd_t, 2U, BMP180_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }
    usos_pal_delay_ms(5U);

    uint8_t out_reg = BMP180_REG_OUT_MSB;
    uint8_t raw_t[2] = {0};
    rc = usos_pal_i2c_tx_rx(dev->cfg.i2c_port, dev->cfg.dev_addr, &out_reg, 1U, raw_t, 2U, BMP180_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }
    int32_t ut = (int32_t)(((uint16_t)raw_t[0] << 8) | raw_t[1]);

    uint8_t oss = dev->cfg.oss;
    uint8_t cmd_p[2] = { BMP180_REG_CTRL_MEAS, (uint8_t)(BMP180_CMD_PRESS_BASE + (oss << 6)) };
    rc = usos_pal_i2c_tx(dev->cfg.i2c_port, dev->cfg.dev_addr, cmd_p, 2U, BMP180_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }
    static const uint32_t oss_delay_ms[4] = { 5U, 8U, 14U, 26U };
    usos_pal_delay_ms(oss_delay_ms[oss]);

    uint8_t raw_p[3] = {0};
    rc = usos_pal_i2c_tx_rx(dev->cfg.i2c_port, dev->cfg.dev_addr, &out_reg, 1U, raw_p, 3U, BMP180_I2C_TIMEOUT_MS);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return map_pal_err(rc);
    }
    int32_t up = (int32_t)((((uint32_t)raw_p[0] << 16) | ((uint32_t)raw_p[1] << 8) | raw_p[2]) >> (8U - oss));

    /* Bosch BMP180 datasheet compensation */
    int32_t x1 = ((ut - (int32_t)dev->cal.ac6) * (int32_t)dev->cal.ac5) >> 15;
    int32_t denom = x1 + (int32_t)dev->cal.md;
    if (denom == 0) {
        return SENSOR_DRV_ERR_COMM;
    }
    int32_t x2 = ((int32_t)dev->cal.mc << 11) / denom;
    int32_t b5 = x1 + x2;
    float temp_c = (float)((b5 + 8) >> 4) * 0.1f;

    int32_t b6 = b5 - 4000;
    x1 = ((int32_t)dev->cal.b2 * ((b6 * b6) >> 12)) >> 11;
    x2 = ((int32_t)dev->cal.ac2 * b6) >> 11;
    int32_t x3 = x1 + x2;
    int32_t b3 = ((((int32_t)dev->cal.ac1 * 4 + x3) << oss) + 2) / 4;
    x1 = ((int32_t)dev->cal.ac3 * b6) >> 13;
    x2 = ((int32_t)dev->cal.b1 * ((b6 * b6) >> 12)) >> 16;
    x3 = ((x1 + x2) + 2) >> 2;
    uint32_t b4 = ((uint32_t)dev->cal.ac4 * (uint32_t)(x3 + 32768)) >> 15;
    if (b4 == 0U) {
        return SENSOR_DRV_ERR_COMM;
    }
    uint32_t b7 = (uint32_t)(up - b3) * (50000U >> oss);
    int32_t p = (b7 < 0x80000000U) ? (int32_t)((b7 * 2U) / b4) : (int32_t)((b7 / b4) * 2U);
    x1 = (p >> 8) * (p >> 8);
    x1 = (x1 * 3038) >> 16;
    x2 = (-7357 * p) >> 16;
    p = p + ((x1 + x2 + 3791) >> 4);

    float pressure_hpa = (float)p / 100.0f;
    if (pressure_hpa < 300.0f || pressure_hpa > 1100.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_pressure_hpa = pressure_hpa;
    if (out_temp_c != NULL) {
        *out_temp_c = temp_c;
    }
    return SENSOR_DRV_OK;
}
