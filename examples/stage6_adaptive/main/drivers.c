#include <stdint.h>

static volatile uint32_t s_cycle = 0U;
static volatile uint32_t s_tx_dht = 0U;
static volatile uint32_t s_tx_bmp = 0U;
static volatile uint32_t s_tx_hcsr = 0U;
static volatile uint32_t s_tx_ldr = 0U;

void Stage6_SetCycle(uint32_t cycle)
{
    s_cycle = cycle;
}

void Stage6_GetTxCounts(uint32_t *dht, uint32_t *bmp, uint32_t *hcsr, uint32_t *ldr)
{
    if (dht)  *dht  = s_tx_dht;
    if (bmp)  *bmp  = s_tx_bmp;
    if (hcsr) *hcsr = s_tx_hcsr;
    if (ldr)  *ldr  = s_tx_ldr;
}

int DHT_Read(float *temperature)
{
    s_tx_dht++;
    /* Scenario B (cycles 30-43): Rapid temperature swings */
    if (s_cycle >= 30U && s_cycle <= 43U) {
        *temperature = 25.0f + (float)((s_cycle - 30U) * 4U);
        return 0;
    }
    /* Scenario A/C: Stable drift */
    *temperature = 25.0f + (float)(s_cycle % 4U) * 0.05f;
    return 0;
}

int BMP280_ReadPressure(float *p_hpa)
{
    s_tx_bmp++;
    /* Scenario C (cycles 44-49): Transient I2C timeout fault */
    if (s_cycle >= 44U && s_cycle <= 49U) {
        return -2;
    }
    *p_hpa = 1013.0f + (float)(s_cycle % 3U) * 0.05f;
    return 0;
}

int HCSR04_ReadDistance(float *dist_cm)
{
    s_tx_hcsr++;
    *dist_cm = 45.0f + (float)(s_cycle % 3U) * 0.1f;
    return 0;
}

int LDR_ReadRaw(float *adc_raw)
{
    s_tx_ldr++;
    *adc_raw = 2000.0f + (float)(s_cycle % 4U) * 2.0f;
    return 0;
}
