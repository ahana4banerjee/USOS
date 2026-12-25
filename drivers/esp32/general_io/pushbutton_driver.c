#include "pushbutton_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include "usos_pal_rtos.h"
#include <stddef.h>

int pushbutton_driver_init(pushbutton_dev_t *dev, const pushbutton_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (dev->cfg.debounce_ms == 0U) {
        dev->cfg.debounce_ms = 20U;
    }

    if (usos_pal_gpio_config(dev->cfg.gpio_pin, USOS_GPIO_MODE_INPUT,
                             dev->cfg.active_low, !dev->cfg.active_low) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }

    int lvl = 0;
    (void)usos_pal_gpio_read(dev->cfg.gpio_pin, &lvl);
    bool pressed = dev->cfg.active_low ? (lvl == 0) : (lvl != 0);
    dev->stable_state = pressed;
    dev->last_raw_state = pressed;
    dev->last_change_ms = usos_pal_tick_ms();
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int pushbutton_driver_reinit(pushbutton_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = false;
    return pushbutton_driver_init(dev, &dev->cfg);
}

int pushbutton_driver_read(pushbutton_dev_t *dev, bool *out_pressed)
{
    if (dev == NULL || out_pressed == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = pushbutton_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    int lvl = 0;
    if (usos_pal_gpio_read(dev->cfg.gpio_pin, &lvl) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    bool raw_pressed = dev->cfg.active_low ? (lvl == 0) : (lvl != 0);
    uint32_t now_ms = usos_pal_tick_ms();

    if (raw_pressed != dev->last_raw_state) {
        dev->last_raw_state = raw_pressed;
        dev->last_change_ms = now_ms;
    } else if ((now_ms - dev->last_change_ms) >= dev->cfg.debounce_ms) {
        dev->stable_state = raw_pressed;
    }

    *out_pressed = dev->stable_state;
    return SENSOR_DRV_OK;
}
