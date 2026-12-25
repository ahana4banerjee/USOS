#include "ntc_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include <math.h>
#include <stddef.h>

int ntc_driver_init(ntc_dev_t *dev, const ntc_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;
    if (dev->cfg.r_series_ohm <= 0.0f) { dev->cfg.r_series_ohm = 10000.0f; }
    if (dev->cfg.r_nominal_ohm <= 0.0f) { dev->cfg.r_nominal_ohm = 10000.0f; }
    if (dev->cfg.beta_k <= 0.0f) { dev->cfg.beta_k = 3950.0f; }
    if (dev->cfg.t_nominal_c <= -273.15f) { dev->cfg.t_nominal_c = 25.0f; }

    int rc = usos_pal_adc_init(dev->cfg.adc_unit, dev->cfg.adc_channel);
    if (rc != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int ntc_driver_reinit(ntc_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->initialized = false;
    return ntc_driver_init(dev, &dev->cfg);
}

int ntc_driver_read(ntc_dev_t *dev, float *out_temp_c)
{
    if (dev == NULL || out_temp_c == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = ntc_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    int raw = 0;
    if (usos_pal_adc_read_raw(dev->cfg.adc_unit, dev->cfg.adc_channel, &raw) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (raw <= 0 || raw >= 4095) {
        return SENSOR_DRV_ERR_RANGE;
    }

    float ratio = (4095.0f / (float)raw) - 1.0f;
    if (ratio <= 0.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }
    float r_ntc = dev->cfg.r_series_ohm / ratio;
    float t0_k = dev->cfg.t_nominal_c + 273.15f;
    float inv_t = (1.0f / t0_k) + (logf(r_ntc / dev->cfg.r_nominal_ohm) / dev->cfg.beta_k);
    if (inv_t <= 0.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }
    float temp_c = (1.0f / inv_t) - 273.15f;
    if (temp_c < -55.0f || temp_c > 150.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_temp_c = temp_c;
    return SENSOR_DRV_OK;
}
