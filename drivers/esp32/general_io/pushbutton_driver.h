#ifndef PUSHBUTTON_DRIVER_H
#define PUSHBUTTON_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t gpio_pin;
    bool active_low;
    uint32_t debounce_ms;
} pushbutton_config_t;

typedef struct {
    pushbutton_config_t cfg;
    bool stable_state;
    bool last_raw_state;
    uint32_t last_change_ms;
    bool initialized;
} pushbutton_dev_t;

int pushbutton_driver_init(pushbutton_dev_t *dev, const pushbutton_config_t *cfg);
int pushbutton_driver_reinit(pushbutton_dev_t *dev);
int pushbutton_driver_read(pushbutton_dev_t *dev, bool *out_pressed);

#ifdef __cplusplus
}
#endif

#endif /* PUSHBUTTON_DRIVER_H */
