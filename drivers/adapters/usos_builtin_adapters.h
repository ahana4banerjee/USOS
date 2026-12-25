#ifndef USOS_BUILTIN_ADAPTERS_H
#define USOS_BUILTIN_ADAPTERS_H

#include "usos_types.h"

#ifdef __cplusplus
extern "C" {
#endif

int usos_builtin_dht22_init(void *ctx);
int usos_builtin_dht22_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_dht22_reinit(void);

int usos_builtin_bmp280_init(void *ctx);
int usos_builtin_bmp280_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_bmp280_reinit(void);

int usos_builtin_hcsr04_init(void *ctx);
int usos_builtin_hcsr04_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_hcsr04_reinit(void);

int usos_builtin_ldr_init(void *ctx);
int usos_builtin_ldr_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_ldr_reinit(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_BUILTIN_ADAPTERS_H */
