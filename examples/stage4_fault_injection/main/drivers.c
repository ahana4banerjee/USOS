#include <math.h>
#include <stdint.h>

/* Deterministic fault-injection phase controlled by example scenario */
static volatile uint32_t s_cycle = 0U;

void Stage4_SetCycle(uint32_t cycle)
{
    s_cycle = cycle;
}

int DHT_Read(float *temperature)
{
    /* Cycles 6-9: NaN + out-of-range faults */
    if (s_cycle == 6U) {
        *temperature = NAN;
        return 0;
    }
    if (s_cycle >= 7U && s_cycle <= 9U) {
        *temperature = 140.0f; /* Out of DHT22 valid range [-40, 80] */
        return 0;
    }
    *temperature = 25.0f + (float)(s_cycle % 3U) * 0.5f;
    return 0;
}

int BMP280_ReadPressure(float *p_hpa)
{
    /* Cycles 3-5: I2C NACK / comm failure (-2) */
    if (s_cycle >= 3U && s_cycle <= 5U) {
        return -2;
    }
    *p_hpa = 1013.25f + (float)(s_cycle % 2U) * 0.25f;
    return 0;
}

int HCSR04_ReadDistance(float *dist_cm)
{
    /* Cycles 10-11: Echo timeout (-2) */
    if (s_cycle == 10U || s_cycle == 11U) {
        return -2;
    }
    *dist_cm = 42.0f + (float)(s_cycle % 4U);
    return 0;
}

int LDR_ReadRaw(float *adc_raw)
{
    /* Cycles 12-16: Stuck/frozen reading */
    if (s_cycle >= 12U && s_cycle <= 16U) {
        *adc_raw = 2048.0f;
        return 0;
    }
    *adc_raw = 1800.0f + (float)(s_cycle % 5U) * 50.0f;
    return 0;
}
