#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "esp_adc/adc_oneshot.h"
#include <stddef.h>

#define USOS_PAL_ADC_UNITS 2U

static adc_oneshot_unit_handle_t s_adc_units[USOS_PAL_ADC_UNITS] = {NULL, NULL};

int usos_pal_adc_init(uint8_t unit, uint8_t channel)
{
    if (unit >= USOS_PAL_ADC_UNITS || channel > 9U) {
        return USOS_PAL_ERR_INVALID;
    }
    /* On classic ESP32 with Wi-Fi enabled, ADC2 cannot be used concurrently */
    usos_platform_info_t info;
    if (usos_pal_platform_get_info(&info) == USOS_PAL_OK &&
        info.mcu == USOS_MCU_ESP32 && unit == 1U &&
        (info.capabilities & (uint32_t)USOS_HW_CAP_WIFI) != 0U) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }

    if (s_adc_units[unit] == NULL) {
        adc_oneshot_unit_init_cfg_t ucfg = {
            .unit_id = (adc_unit_t)unit,
            .ulp_mode = ADC_ULP_MODE_DISABLE
        };
        if (adc_oneshot_new_unit(&ucfg, &s_adc_units[unit]) != ESP_OK) {
            return USOS_PAL_ERR_COMM;
        }
    }

    adc_oneshot_chan_cfg_t ccfg = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };
    return (adc_oneshot_config_channel(s_adc_units[unit], (adc_channel_t)channel, &ccfg) == ESP_OK)
               ? USOS_PAL_OK
               : USOS_PAL_ERR_COMM;
}

int usos_pal_adc_read_raw(uint8_t unit, uint8_t channel, int *out_raw)
{
    if (unit >= USOS_PAL_ADC_UNITS || out_raw == NULL) {
        return USOS_PAL_ERR_INVALID;
    }
    if (s_adc_units[unit] == NULL) {
        int rc = usos_pal_adc_init(unit, channel);
        if (rc != USOS_PAL_OK) {
            return rc;
        }
    }
    return (adc_oneshot_read(s_adc_units[unit], (adc_channel_t)channel, out_raw) == ESP_OK)
               ? USOS_PAL_OK
               : USOS_PAL_ERR_COMM;
}
