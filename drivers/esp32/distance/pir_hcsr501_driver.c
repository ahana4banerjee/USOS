#include "pir_hcsr501_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include "usos_pal_rtos.h"
#include <stddef.h>

int pir_driver_init(pir_dev_t *dev, const pir_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (usos_pal_gpio_config(dev->cfg.gpio_pin, USOS_GPIO_MODE_INPUT, false, true) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    dev->init_ms = usos_pal_tick_ms();
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int pir_driver_reinit(pir_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = false;
    return pir_driver_init(dev, &dev->cfg);
}

int pir_driver_read(pir_dev_t *dev, bool *out_motion, bool *out_stabilized)
{
    if (dev == NULL || out_motion == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = pir_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    uint32_t elapsed = usos_pal_tick_ms() - dev->init_ms;
    bool stable = (elapsed >= dev->cfg.warmup_ms);
    if (out_stabilized != NULL) {
        *out_stabilized = stable;
    }

    int lvl = 0;
    if (usos_pal_gpio_read(dev->cfg.gpio_pin, &lvl) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    *out_motion = stable ? (lvl != 0) : false;
    return SENSOR_DRV_OK;
}
