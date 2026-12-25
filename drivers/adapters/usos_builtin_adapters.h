#ifndef USOS_BUILTIN_ADAPTERS_H
#define USOS_BUILTIN_ADAPTERS_H

#include "usos_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Existing 4 baseline sensors */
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

/* Stage 11 — 11 new bundled sensors */
int usos_builtin_ds18b20_init(void *ctx);
int usos_builtin_ds18b20_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_ds18b20_reinit(void);

int usos_builtin_bmp180_init(void *ctx);
int usos_builtin_bmp180_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_bmp180_reinit(void);

int usos_builtin_ntc_init(void *ctx);
int usos_builtin_ntc_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_ntc_reinit(void);

int usos_builtin_mpu6050_init(void *ctx);
int usos_builtin_mpu6050_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_mpu6050_reinit(void);

int usos_builtin_pir_init(void *ctx);
int usos_builtin_pir_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_pir_reinit(void);

int usos_builtin_pot_init(void *ctx);
int usos_builtin_pot_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_pot_reinit(void);

int usos_builtin_joystick_init(void *ctx);
int usos_builtin_joystick_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_joystick_reinit(void);

int usos_builtin_pushbutton_init(void *ctx);
int usos_builtin_pushbutton_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_pushbutton_reinit(void);

int usos_builtin_mq2_init(void *ctx);
int usos_builtin_mq2_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_mq2_reinit(void);

int usos_builtin_hx711_init(void *ctx);
int usos_builtin_hx711_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_hx711_reinit(void);

int usos_builtin_mfrc522_init(void *ctx);
int usos_builtin_mfrc522_read(void *ctx, usos_sensor_sample_t *out_sample);
int usos_builtin_mfrc522_reinit(void);
int usos_builtin_mfrc522_hw_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* USOS_BUILTIN_ADAPTERS_H */
