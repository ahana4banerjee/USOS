#ifndef DRIVERS_H
#define DRIVERS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Layer 2 application-facing sensor APIs (intercepted by USOS --wrap) */
int DHT_Read(float *temperature);
int BMP280_ReadPressure(float *pressure_hpa);
int HCSR04_ReadDistance(float *distance_cm);
int LDR_ReadRaw(float *adc_raw);

/* Extended multi-metric interfaces (backward-compatible) */
int DHT_ReadAll(float *temperature, float *humidity);
float DHT_GetLastHumidity(void);
int BMP280_ReadAll(float *pressure_hpa, float *temperature);
int LDR_ReadVoltage(float *volts);

/* Stage 5 Recovery lifecycle callbacks */
int DHT_Reinit(void);
int BMP280_Reinit(void);
int HCSR04_Reinit(void);
int LDR_Reinit(void);

#ifdef __cplusplus
}
#endif

#endif /* DRIVERS_H */
