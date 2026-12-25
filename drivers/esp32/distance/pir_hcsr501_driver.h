#ifndef PIR_HCSR501_DRIVER_H
#define PIR_HCSR501_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t gpio_pin;
    uint32_t warmup_ms;
} pir_config_t;

typedef struct {
    pir_config_t cfg;
    uint32_t init_ms;
    bool initialized;
} pir_dev_t;

int pir_driver_init(pir_dev_t *dev, const pir_config_t *cfg);
int pir_driver_reinit(pir_dev_t *dev);
int pir_driver_read(pir_dev_t *dev, bool *out_motion, bool *out_stabilized);

#ifdef __cplusplus
}
#endif

#endif /* PIR_HCSR501_DRIVER_H */
