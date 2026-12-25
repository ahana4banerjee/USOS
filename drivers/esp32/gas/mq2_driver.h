#ifndef MQ2_DRIVER_H
#define MQ2_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t adc_unit;
    uint8_t adc_channel;
} mq2_config_t;

typedef struct {
    mq2_config_t cfg;
    bool initialized;
} mq2_dev_t;

int mq2_driver_init(mq2_dev_t *dev, const mq2_config_t *cfg);
int mq2_driver_reinit(mq2_dev_t *dev);
int mq2_driver_read(mq2_dev_t *dev, int32_t *out_raw, float *out_volts);

#ifdef __cplusplus
}
#endif

#endif /* MQ2_DRIVER_H */
