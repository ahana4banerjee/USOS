#include "bmp280_driver.h"
#include "sensor_driver_types.h"
#include <stdbool.h>
#include <stddef.h>

#define BMP280_REG_CALIB_START 0x88U
#define BMP280_REG_CHIP_ID     0xD0U
#define BMP280_REG_CTRL_MEAS   0xF4U
#define BMP280_REG_CONFIG      0xF5U
#define BMP280_REG_PRESS_MSB   0xF7U
#define BMP280_EXPECTED_ID     0x58U
#define BMP280_I2C_TIMEOUT_MS  50

typedef struct {
    uint16_t dig_T1;
    int16_t dig_T2;
    int16_t dig_T3;
    uint16_t dig_P1;
    int16_t dig_P2;
    int16_t dig_P3;
    int16_t dig_P4;
    int16_t dig_P5;
    int16_t dig_P6;
    int16_t dig_P7;
    int16_t dig_P8;
    int16_t dig_P9;
} bmp280_calib_t;

static bmp280_config_t s_cfg = {
    .i2c_port = I2C_NUM_0,
    .sda_gpio = GPIO_NUM_21,
    .scl_gpio = GPIO_NUM_22,
    .dev_addr = 0x76U,
    .clk_speed_hz = 100000U
};

static i2c_master_bus_handle_t s_bus = NULL;
static i2c_master_dev_handle_t s_dev = NULL;
static bmp280_calib_t s_cal;
static bool s_initialized = false;

static int map_esp_err(esp_err_t err)
{
    if (err == ESP_OK) {
        return SENSOR_DRV_OK;
    }
    if (err == ESP_ERR_TIMEOUT) {
        return SENSOR_DRV_ERR_TIMEOUT;
    }
    return SENSOR_DRV_ERR_COMM;
}

static int reg_read(uint8_t reg, uint8_t *buf, size_t len)
{
    if (s_dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    esp_err_t err = i2c_master_transmit_receive(s_dev, &reg, 1U, buf, len, BMP280_I2C_TIMEOUT_MS);
    return map_esp_err(err);
}

static int reg_write(uint8_t reg, uint8_t val)
{
    if (s_dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    uint8_t pkt[2] = { reg, val };
    esp_err_t err = i2c_master_transmit(s_dev, pkt, sizeof(pkt), BMP280_I2C_TIMEOUT_MS);
    return map_esp_err(err);
}

static void deinit_handles(void)
{
    if (s_dev != NULL) {
        i2c_master_bus_rm_device(s_dev);
        s_dev = NULL;
    }
    if (s_bus != NULL) {
        i2c_del_master_bus(s_bus);
        s_bus = NULL;
    }
    s_initialized = false;
}

static uint16_t u16_le(const uint8_t *b)
{
    return (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
}

static int16_t s16_le(const uint8_t *b)
{
    return (int16_t)u16_le(b);
}

int bmp280_driver_init(const bmp280_config_t *cfg)
{
    if (cfg != NULL) {
        s_cfg = *cfg;
    }

    if (s_bus == NULL) {
        i2c_master_bus_config_t bus_cfg = {
            .i2c_port = s_cfg.i2c_port,
            .sda_io_num = s_cfg.sda_gpio,
            .scl_io_num = s_cfg.scl_gpio,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7U,
            .flags.enable_internal_pullup = true
        };
        if (i2c_new_master_bus(&bus_cfg, &s_bus) != ESP_OK) {
            s_initialized = false;
            return SENSOR_DRV_ERR_COMM;
        }
    }

    if (s_dev == NULL) {
        i2c_device_config_t dev_cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = s_cfg.dev_addr,
            .scl_speed_hz = s_cfg.clk_speed_hz
        };
        if (i2c_master_bus_add_device(s_bus, &dev_cfg, &s_dev) != ESP_OK) {
            deinit_handles();
            return SENSOR_DRV_ERR_COMM;
        }
    }

    uint8_t chip_id = 0U;
    int rc = reg_read(BMP280_REG_CHIP_ID, &chip_id, 1U);
    if (rc != SENSOR_DRV_OK || chip_id != BMP280_EXPECTED_ID) {
        s_initialized = false;
        return (rc != SENSOR_DRV_OK) ? rc : SENSOR_DRV_ERR_COMM;
    }

    uint8_t cal[24] = {0};
    rc = reg_read(BMP280_REG_CALIB_START, cal, sizeof(cal));
    if (rc != SENSOR_DRV_OK) {
        s_initialized = false;
        return rc;
    }

    s_cal.dig_T1 = u16_le(&cal[0]);
    s_cal.dig_T2 = s16_le(&cal[2]);
    s_cal.dig_T3 = s16_le(&cal[4]);
    s_cal.dig_P1 = u16_le(&cal[6]);
    s_cal.dig_P2 = s16_le(&cal[8]);
    s_cal.dig_P3 = s16_le(&cal[10]);
    s_cal.dig_P4 = s16_le(&cal[12]);
    s_cal.dig_P5 = s16_le(&cal[14]);
    s_cal.dig_P6 = s16_le(&cal[16]);
    s_cal.dig_P7 = s16_le(&cal[18]);
    s_cal.dig_P8 = s16_le(&cal[20]);
    s_cal.dig_P9 = s16_le(&cal[22]);

    /* Normal mode, x1 temperature & x1 pressure oversampling, 1000 ms standby */
    rc = reg_write(BMP280_REG_CONFIG, 0xA0U);
    if (rc == SENSOR_DRV_OK) {
        rc = reg_write(BMP280_REG_CTRL_MEAS, 0x27U);
    }
    if (rc != SENSOR_DRV_OK) {
        s_initialized = false;
        return rc;
    }

    s_initialized = true;
    return SENSOR_DRV_OK;
}

int bmp280_driver_reinit(void)
{
    if (s_bus != NULL) {
        (void)i2c_master_bus_reset(s_bus);
    }
    s_initialized = false;
    return bmp280_driver_init(NULL);
}

int bmp280_driver_read(float *out_pressure_hpa, float *out_temp_c)
{
    if (out_pressure_hpa == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!s_initialized) {
        int irc = bmp280_driver_init(NULL);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    uint8_t raw[6] = {0};
    int rc = reg_read(BMP280_REG_PRESS_MSB, raw, sizeof(raw));
    if (rc != SENSOR_DRV_OK) {
        s_initialized = false;
        return rc;
    }

    int32_t adc_P = ((int32_t)raw[0] << 12) | ((int32_t)raw[1] << 4) | ((int32_t)raw[2] >> 4);
    int32_t adc_T = ((int32_t)raw[3] << 12) | ((int32_t)raw[4] << 4) | ((int32_t)raw[5] >> 4);

    /* Bosch BMP280 datasheet 32-bit/64-bit compensation */
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)s_cal.dig_T1 << 1))) * ((int32_t)s_cal.dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)s_cal.dig_T1)) *
                      ((adc_T >> 4) - ((int32_t)s_cal.dig_T1))) >> 12) *
                    ((int32_t)s_cal.dig_T3)) >> 14;
    int32_t t_fine = var1 + var2;
    int32_t temp_01c = (t_fine * 5 + 128) >> 8;

    int64_t p_v1 = (int64_t)t_fine - 128000;
    int64_t p_v2 = p_v1 * p_v1 * (int64_t)s_cal.dig_P6;
    p_v2 = p_v2 + ((p_v1 * (int64_t)s_cal.dig_P5) << 17);
    p_v2 = p_v2 + (((int64_t)s_cal.dig_P4) << 35);
    p_v1 = ((p_v1 * p_v1 * (int64_t)s_cal.dig_P3) >> 8) +
           ((p_v1 * (int64_t)s_cal.dig_P2) << 12);
    p_v1 = (((((int64_t)1) << 47) + p_v1) * ((int64_t)s_cal.dig_P1)) >> 33;
    if (p_v1 == 0) {
        return SENSOR_DRV_ERR_COMM;
    }

    int64_t p = 1048576 - adc_P;
    p = (((p << 31) - p_v2) * 3125) / p_v1;
    p_v1 = (((int64_t)s_cal.dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    p_v2 = (((int64_t)s_cal.dig_P8) * p) >> 19;
    p = ((p + p_v1 + p_v2) >> 8) + (((int64_t)s_cal.dig_P7) << 4);

    float pressure_hpa = (float)p / 25600.0f;
    float temp_c = (float)temp_01c / 100.0f;

    if (pressure_hpa < 300.0f || pressure_hpa > 1100.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_pressure_hpa = pressure_hpa;
    if (out_temp_c != NULL) {
        *out_temp_c = temp_c;
    }
    return SENSOR_DRV_OK;
}
