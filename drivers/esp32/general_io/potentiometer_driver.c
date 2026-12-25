#include "potentiometer_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include <stddef.h>

int pot_driver_init(pot_dev_t *dev, const pot_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (usos_pal_adc_init(dev->cfg.adc_unit, dev->cfg.adc_channel) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int pot_driver_reinit(pot_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = false;
    return pot_driver_init(dev, &dev->cfg);
}

int pot_driver_read(pot_dev_t *dev, int32_t *out_raw, float *out_pct)
{
    if (dev == NULL || out_raw == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = pot_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    int raw = 0;
    if (usos_pal_adc_read_raw(dev->cfg.adc_unit, dev->cfg.adc_channel, &raw) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (raw < 0 || raw > 4095) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_raw = (int32_t)raw;
    if (out_pct != NULL) {
        *out_pct = ((float)raw * 100.0f) / 4095.0f;
    }
    return SENSOR_DRV_OK;
}
