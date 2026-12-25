#ifndef DS18B20_DRIVER_H
#define DS18B20_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t data_pin;
    uint8_t rom_code[8];
    bool use_rom;
} ds18b20_config_t;

typedef struct {
    ds18b20_config_t cfg;
    bool initialized;
} ds18b20_dev_t;

int ds18b20_driver_init(ds18b20_dev_t *dev, const ds18b20_config_t *cfg);
int ds18b20_driver_reinit(ds18b20_dev_t *dev);
int ds18b20_driver_read(ds18b20_dev_t *dev, float *out_temp_c);

#ifdef __cplusplus
}
#endif

#endif /* DS18B20_DRIVER_H */
