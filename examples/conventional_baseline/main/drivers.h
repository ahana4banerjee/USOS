#ifndef CONV_DRIVERS_H
#define CONV_DRIVERS_H

#include <stdbool.h>
#include <stdint.h>

int conv_drivers_init_all(void);

int conv_dht22_read(float *temp_c, float *hum_pct);
int conv_bmp180_read(float *press_hpa, float *temp_c);
int conv_mpu6050_read(float *ax, float *ay, float *az, float *gx, float *gy, float *gz, float *temp_c);
int conv_hcsr04_read(float *dist_cm);
int conv_pir_read(bool *motion);
int conv_ldr_read(float *adc_raw);
int conv_ntc_read(float *temp_c);
int conv_mq2_read(int32_t *adc_raw, float *volts);
int conv_pot_read(int32_t *adc_raw, float *pct);
int conv_joystick_read(int32_t *x, int32_t *y, bool *btn);
int conv_mfrc522_read(bool *card_present, int32_t *uid);
int conv_pushbutton_read(bool *pressed);

#endif
