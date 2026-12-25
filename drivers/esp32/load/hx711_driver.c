#include "hx711_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include "usos_pal_rtos.h"
#include <stddef.h>

#define HX711_READY_TIMEOUT_MS 200U

int hx711_driver_init(hx711_dev_t *dev, const hx711_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (dev->cfg.gain_pulses < 1U || dev->cfg.gain_pulses > 3U) {
        dev->cfg.gain_pulses = 1U;
    }

    if (usos_pal_gpio_config(dev->cfg.dout_pin, USOS_GPIO_MODE_INPUT, false, false) != USOS_PAL_OK ||
        usos_pal_gpio_config(dev->cfg.sck_pin, USOS_GPIO_MODE_OUTPUT, false, false) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    (void)usos_pal_gpio_write(dev->cfg.sck_pin, 0);
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int hx711_driver_reinit(hx711_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    /* Power-down pulse > 60 us then release */
    (void)usos_pal_gpio_write(dev->cfg.sck_pin, 1);
    usos_pal_delay_us(80U);
    (void)usos_pal_gpio_write(dev->cfg.sck_pin, 0);
    dev->initialized = false;
    return hx711_driver_init(dev, &dev->cfg);
}

int hx711_driver_read(hx711_dev_t *dev, int32_t *out_raw, float *out_weight, bool *out_weight_valid)
{
    if (dev == NULL || out_raw == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = hx711_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    uint32_t start_ms = usos_pal_tick_ms();
    int dout = 1;
    while (true) {
        if (usos_pal_gpio_read(dev->cfg.dout_pin, &dout) != USOS_PAL_OK) {
            return SENSOR_DRV_ERR_COMM;
        }
        if (dout == 0) {
            break;
        }
        if ((usos_pal_tick_ms() - start_ms) >= HX711_READY_TIMEOUT_MS) {
            return SENSOR_DRV_ERR_TIMEOUT;
        }
        usos_pal_delay_us(500U);
    }

    uint32_t raw_u = 0U;
    for (int i = 0; i < 24; ++i) {
        (void)usos_pal_gpio_write(dev->cfg.sck_pin, 1);
        usos_pal_delay_us(1U);
        int bit = 0;
        (void)usos_pal_gpio_read(dev->cfg.dout_pin, &bit);
        raw_u = (raw_u << 1) | (uint32_t)(bit ? 1U : 0U);
        (void)usos_pal_gpio_write(dev->cfg.sck_pin, 0);
        usos_pal_delay_us(1U);
    }

    for (uint8_t g = 0U; g < dev->cfg.gain_pulses; ++g) {
        (void)usos_pal_gpio_write(dev->cfg.sck_pin, 1);
        usos_pal_delay_us(1U);
        (void)usos_pal_gpio_write(dev->cfg.sck_pin, 0);
        usos_pal_delay_us(1U);
    }

    /* Sign-extend 24-bit two's complement */
    if ((raw_u & 0x00800000U) != 0U) {
        raw_u |= 0xFF000000U;
    }
    int32_t raw = (int32_t)raw_u;
    *out_raw = raw;

    if (out_weight != NULL && out_weight_valid != NULL) {
        if (dev->cfg.scale_counts_per_unit > 0.0f || dev->cfg.scale_counts_per_unit < 0.0f) {
            *out_weight = (float)(raw - dev->cfg.tare_offset) / dev->cfg.scale_counts_per_unit;
            *out_weight_valid = true;
        } else {
            *out_weight = 0.0f;
            *out_weight_valid = false;
        }
    }
    return SENSOR_DRV_OK;
}
