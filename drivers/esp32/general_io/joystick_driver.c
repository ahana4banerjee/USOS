#include "joystick_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include <stddef.h>

int joystick_driver_init(joystick_dev_t *dev, const joystick_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;

    if (usos_pal_adc_init(dev->cfg.adc_unit, dev->cfg.x_channel) != USOS_PAL_OK ||
        usos_pal_adc_init(dev->cfg.adc_unit, dev->cfg.y_channel) != USOS_PAL_OK ||
        usos_pal_gpio_config(dev->cfg.btn_pin, USOS_GPIO_MODE_INPUT,
                             dev->cfg.btn_active_low, !dev->cfg.btn_active_low) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int joystick_driver_reinit(joystick_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = false;
    return joystick_driver_init(dev, &dev->cfg);
}

int joystick_driver_read(joystick_dev_t *dev, int32_t *out_x, int32_t *out_y, bool *out_pressed)
{
    if (dev == NULL || out_x == NULL || out_y == NULL || out_pressed == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = joystick_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    int rx = 0, ry = 0, lvl = 1;
    if (usos_pal_adc_read_raw(dev->cfg.adc_unit, dev->cfg.x_channel, &rx) != USOS_PAL_OK ||
        usos_pal_adc_read_raw(dev->cfg.adc_unit, dev->cfg.y_channel, &ry) != USOS_PAL_OK ||
        usos_pal_gpio_read(dev->cfg.btn_pin, &lvl) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (rx < 0 || rx > 4095 || ry < 0 || ry > 4095) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_x = (int32_t)rx;
    *out_y = (int32_t)ry;
    *out_pressed = dev->cfg.btn_active_low ? (lvl == 0) : (lvl != 0);
    return SENSOR_DRV_OK;
}
