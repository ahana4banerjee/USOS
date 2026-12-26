#include "ldr_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include <stdbool.h>
#include <stddef.h>

/* GPIO 34 maps to ADC1_CHANNEL_6 on ESP32 */
static ldr_config_t s_cfg = {
    .unit = ADC_UNIT_1,
    .channel = ADC_CHANNEL_6,
    .atten = ADC_ATTEN_DB_12
};

static bool s_initialized = false;

int ldr_driver_init(const ldr_config_t *cfg)
{
    if (cfg != NULL) {
        s_cfg = *cfg;
    }

    if (usos_pal_adc_init((uint8_t)s_cfg.unit, (uint8_t)s_cfg.channel) != USOS_PAL_OK) {
        s_initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }

    s_initialized = true;
    return SENSOR_DRV_OK;
}

int ldr_driver_reinit(void)
{
    s_initialized = false;
    return ldr_driver_init(NULL);
}

int ldr_driver_read_raw(float *out_raw, float *out_volts)
{
    if (out_raw == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!s_initialized && ldr_driver_init(NULL) != SENSOR_DRV_OK) {
        return SENSOR_DRV_ERR_COMM;
    }

    int raw = 0;
    int rc = usos_pal_adc_read_raw((uint8_t)s_cfg.unit, (uint8_t)s_cfg.channel, &raw);
    if (rc == USOS_PAL_ERR_TIMEOUT) {
        return SENSOR_DRV_ERR_TIMEOUT;
    }
    if (rc != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (raw < 0 || raw > 4095) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_raw = (float)raw;
    if (out_volts != NULL) {
        *out_volts = ((float)raw * 3.3f) / 4095.0f;
    }
    return SENSOR_DRV_OK;
}
