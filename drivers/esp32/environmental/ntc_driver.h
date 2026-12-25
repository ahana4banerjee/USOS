#ifndef NTC_DRIVER_H
#define NTC_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t adc_unit;
    uint8_t adc_channel;
    float r_series_ohm;
    float r_nominal_ohm;
    float t_nominal_c;
    float beta_k;
} ntc_config_t;

typedef struct {
    ntc_config_t cfg;
    bool initialized;
} ntc_dev_t;

int ntc_driver_init(ntc_dev_t *dev, const ntc_config_t *cfg);
int ntc_driver_reinit(ntc_dev_t *dev);
int ntc_driver_read(ntc_dev_t *dev, float *out_temp_c);

#ifdef __cplusplus
}
#endif

#endif /* NTC_DRIVER_H */
