#ifndef POTENTIOMETER_DRIVER_H
#define POTENTIOMETER_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t adc_unit;
    uint8_t adc_channel;
} pot_config_t;

typedef struct {
    pot_config_t cfg;
    bool initialized;
} pot_dev_t;

int pot_driver_init(pot_dev_t *dev, const pot_config_t *cfg);
int pot_driver_reinit(pot_dev_t *dev);
int pot_driver_read(pot_dev_t *dev, int32_t *out_raw, float *out_pct);

#ifdef __cplusplus
}
#endif

#endif /* POTENTIOMETER_DRIVER_H */
