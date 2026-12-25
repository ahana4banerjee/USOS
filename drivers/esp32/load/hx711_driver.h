#ifndef HX711_DRIVER_H
#define HX711_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t dout_pin;
    uint16_t sck_pin;
    uint8_t gain_pulses; /**< 1 = 128 (Ch A), 2 = 32 (Ch B), 3 = 64 (Ch A) */
    int32_t tare_offset;
    float scale_counts_per_unit;
} hx711_config_t;

typedef struct {
    hx711_config_t cfg;
    bool initialized;
} hx711_dev_t;

int hx711_driver_init(hx711_dev_t *dev, const hx711_config_t *cfg);
int hx711_driver_reinit(hx711_dev_t *dev);
int hx711_driver_read(hx711_dev_t *dev, int32_t *out_raw, float *out_weight, bool *out_weight_valid);

#ifdef __cplusplus
}
#endif

#endif /* HX711_DRIVER_H */
