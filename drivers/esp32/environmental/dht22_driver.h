#ifndef DHT22_DRIVER_H
#define DHT22_DRIVER_H

#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    gpio_num_t data_gpio;
} dht22_config_t;

int dht22_driver_init(const dht22_config_t *cfg);
int dht22_driver_reinit(void);
int dht22_driver_read(float *out_temp_c, float *out_humidity_pct);
float dht22_driver_last_humidity(void);

#ifdef __cplusplus
}
#endif

#endif /* DHT22_DRIVER_H */
