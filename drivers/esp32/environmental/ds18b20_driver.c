#include "ds18b20_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "usos_pal_rtos.h"
#include <stddef.h>
#include <string.h>

#define DS18B20_CMD_SKIP_ROM    0xCCU
#define DS18B20_CMD_MATCH_ROM   0x55U
#define DS18B20_CMD_CONVERT_T   0x44U
#define DS18B20_CMD_READ_SCRATCH 0xBEU

static uint8_t crc8_maxim(const uint8_t *data, size_t len)
{
    uint8_t crc = 0U;
    for (size_t i = 0U; i < len; ++i) {
        uint8_t b = data[i];
        for (int bit = 0; bit < 8; ++bit) {
            uint8_t mix = (crc ^ b) & 0x01U;
            crc >>= 1;
            if (mix != 0U) {
                crc ^= 0x8CU;
            }
            b >>= 1;
        }
    }
    return crc;
}

static int select_device(const ds18b20_dev_t *dev)
{
    bool presence = false;
    int rc = usos_pal_onewire_reset(dev->cfg.data_pin, &presence);
    if (rc != USOS_PAL_OK || !presence) {
        return SENSOR_DRV_ERR_TIMEOUT;
    }

    if (dev->cfg.use_rom) {
        if (usos_pal_onewire_write_byte(dev->cfg.data_pin, DS18B20_CMD_MATCH_ROM) != USOS_PAL_OK) {
            return SENSOR_DRV_ERR_COMM;
        }
        for (int i = 0; i < 8; ++i) {
            if (usos_pal_onewire_write_byte(dev->cfg.data_pin, dev->cfg.rom_code[i]) != USOS_PAL_OK) {
                return SENSOR_DRV_ERR_COMM;
            }
        }
    } else {
        if (usos_pal_onewire_write_byte(dev->cfg.data_pin, DS18B20_CMD_SKIP_ROM) != USOS_PAL_OK) {
            return SENSOR_DRV_ERR_COMM;
        }
    }
    return SENSOR_DRV_OK;
}

int ds18b20_driver_init(ds18b20_dev_t *dev, const ds18b20_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, cfg->data_pin) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;

    bool presence = false;
    int rc = usos_pal_onewire_reset(dev->cfg.data_pin, &presence);
    if (rc != USOS_PAL_OK || !presence) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_TIMEOUT;
    }
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int ds18b20_driver_reinit(ds18b20_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = false;
    return ds18b20_driver_init(dev, &dev->cfg);
}

int ds18b20_driver_read(ds18b20_dev_t *dev, float *out_temp_c)
{
    if (dev == NULL || out_temp_c == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = ds18b20_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    int rc = select_device(dev);
    if (rc != SENSOR_DRV_OK) {
        return rc;
    }
    if (usos_pal_onewire_write_byte(dev->cfg.data_pin, DS18B20_CMD_CONVERT_T) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }

    /* Wait 750 ms for 12-bit DS18B20 conversion */
    usos_pal_delay_ms(750U);

    rc = select_device(dev);
    if (rc != SENSOR_DRV_OK) {
        return rc;
    }
    if (usos_pal_onewire_write_byte(dev->cfg.data_pin, DS18B20_CMD_READ_SCRATCH) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }

    uint8_t scratch[9] = {0};
    for (int i = 0; i < 9; ++i) {
        if (usos_pal_onewire_read_byte(dev->cfg.data_pin, &scratch[i]) != USOS_PAL_OK) {
            return SENSOR_DRV_ERR_COMM;
        }
    }

    if (crc8_maxim(scratch, 8U) != scratch[8]) {
        return SENSOR_DRV_ERR_COMM;
    }

    int16_t raw = (int16_t)(((uint16_t)scratch[1] << 8) | scratch[0]);
    float temp_c = (float)raw * 0.0625f;
    if (temp_c < -55.0f || temp_c > 125.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_temp_c = temp_c;
    return SENSOR_DRV_OK;
}
