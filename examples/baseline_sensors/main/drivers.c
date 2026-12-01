#include <stdint.h>

static uint32_t s_tick = 0U;

int DHT_Read(float *temperature)         { s_tick++; *temperature = 26.5f + (float)(s_tick % 3U) * 0.1f; return 0; }
int BMP280_ReadPressure(float *p_hpa)    { *p_hpa = 1013.25f + (float)(s_tick % 3U) * 0.05f; return 0; }
int HCSR04_ReadDistance(float *dist_cm)  { *dist_cm = 45.0f + (float)(s_tick % 3U) * 0.5f; return 0; }
int LDR_ReadRaw(float *adc_raw)          { *adc_raw = 2048.0f + (float)(s_tick % 3U) * 10.0f; return 0; }
