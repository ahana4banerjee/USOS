#ifndef HCSR04_DRIVER_H
#define HCSR04_DRIVER_H

#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    gpio_num_t trig_gpio;
    gpio_num_t echo_gpio;
} hcsr04_config_t;

int hcsr04_driver_init(const hcsr04_config_t *cfg);
int hcsr04_driver_reinit(void);
int hcsr04_driver_read(float *out_distance_cm);

#ifdef __cplusplus
}
#endif

#endif /* HCSR04_DRIVER_H */
