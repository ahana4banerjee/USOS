#ifndef BMP180_DRIVER_H
#define BMP180_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t i2c_port;
    uint16_t sda_pin;
    uint16_t scl_pin;
    uint8_t dev_addr;
    uint8_t oss;
} bmp180_config_t;

typedef struct {
    int16_t ac1, ac2, ac3;
    uint16_t ac4, ac5, ac6;
    int16_t b1, b2, mb, mc, md;
} bmp180_calib_t;

typedef struct {
    bmp180_config_t cfg;
    bmp180_calib_t cal;
    bool initialized;
} bmp180_dev_t;

int bmp180_driver_init(bmp180_dev_t *dev, const bmp180_config_t *cfg);
int bmp180_driver_reinit(bmp180_dev_t *dev);
int bmp180_driver_read(bmp180_dev_t *dev, float *out_pressure_hpa, float *out_temp_c);

#ifdef __cplusplus
}
#endif

#endif /* BMP180_DRIVER_H */
