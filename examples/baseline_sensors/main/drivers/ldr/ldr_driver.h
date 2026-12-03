#ifndef LDR_DRIVER_H
#define LDR_DRIVER_H

#include "esp_adc/adc_oneshot.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    adc_unit_t unit;
    adc_channel_t channel;
    adc_atten_t atten;
} ldr_config_t;

int ldr_driver_init(const ldr_config_t *cfg);
int ldr_driver_reinit(void);
int ldr_driver_read_raw(float *out_raw, float *out_volts);

#ifdef __cplusplus
}
#endif

#endif /* LDR_DRIVER_H */
