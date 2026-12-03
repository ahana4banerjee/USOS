#ifndef BMP280_DRIVER_H
#define BMP280_DRIVER_H

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    i2c_port_num_t i2c_port;
    gpio_num_t sda_gpio;
    gpio_num_t scl_gpio;
    uint8_t dev_addr;
    uint32_t clk_speed_hz;
} bmp280_config_t;

int bmp280_driver_init(const bmp280_config_t *cfg);
int bmp280_driver_reinit(void);
int bmp280_driver_read(float *out_pressure_hpa, float *out_temp_c);

#ifdef __cplusplus
}
#endif

#endif /* BMP280_DRIVER_H */
