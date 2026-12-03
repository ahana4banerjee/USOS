#include "ldr_driver.h"
#include "sensor_driver_types.h"
#include <stdbool.h>
#include <stddef.h>

/* GPIO 34 maps to ADC1_CHANNEL_6 on ESP32 */
static ldr_config_t s_cfg = {
    .unit = ADC_UNIT_1,
    .channel = ADC_CHANNEL_6,
    .atten = ADC_ATTEN_DB_12
};

static adc_oneshot_unit_handle_t s_adc_handle = NULL;
static bool s_initialized = false;

int ldr_driver_init(const ldr_config_t *cfg)
{
    if (cfg != NULL) {
        s_cfg = *cfg;
    }

    if (s_adc_handle == NULL) {
        adc_oneshot_unit_init_cfg_t unit_cfg = {
            .unit_id = s_cfg.unit,
            .ulp_mode = ADC_ULP_MODE_DISABLE
        };
        if (adc_oneshot_new_unit(&unit_cfg, &s_adc_handle) != ESP_OK) {
            s_initialized = false;
            return SENSOR_DRV_ERR_COMM;
        }
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = s_cfg.atten,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };
    if (adc_oneshot_config_channel(s_adc_handle, s_cfg.channel, &chan_cfg) != ESP_OK) {
        s_initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }

    s_initialized = true;
    return SENSOR_DRV_OK;
}

int ldr_driver_reinit(void)
{
    if (s_adc_handle != NULL) {
        (void)adc_oneshot_del_unit(s_adc_handle);
        s_adc_handle = NULL;
    }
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
    if (adc_oneshot_read(s_adc_handle, s_cfg.channel, &raw) != ESP_OK) {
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
