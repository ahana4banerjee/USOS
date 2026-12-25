#ifndef JOYSTICK_DRIVER_H
#define JOYSTICK_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t adc_unit;
    uint8_t x_channel;
    uint8_t y_channel;
    uint16_t btn_pin;
    bool btn_active_low;
} joystick_config_t;

typedef struct {
    joystick_config_t cfg;
    bool initialized;
} joystick_dev_t;

int joystick_driver_init(joystick_dev_t *dev, const joystick_config_t *cfg);
int joystick_driver_reinit(joystick_dev_t *dev);
int joystick_driver_read(joystick_dev_t *dev, int32_t *out_x, int32_t *out_y, bool *out_pressed);

#ifdef __cplusplus
}
#endif

#endif /* JOYSTICK_DRIVER_H */
