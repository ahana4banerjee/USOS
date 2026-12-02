#include <stdbool.h>
#include <stdint.h>

static volatile uint32_t s_cycle = 0U;
static volatile uint32_t s_bmp_transient_fails = 0U;
static volatile bool s_bmp_hw_locked = false;
static volatile bool s_dht_corrupted = false;
static volatile bool s_hcsr_disconnected = false;
static volatile bool s_ldr_faulty = false;

void Stage5_SetCycle(uint32_t cycle)
{
    s_cycle = cycle;
    if (cycle == 3U) {
        /* Scenario 1: Transient I2C glitch on BMP280 (clears after 3 failed reads) */
        s_bmp_transient_fails = 3U;
    } else if (cycle == 10U) {
        /* Scenario 2: Permanent disconnect on HC-SR04 -> escalates to ISOLATED */
        s_hcsr_disconnected = true;
    } else if (cycle == 18U) {
        /* Scenario 3: Driver state corruption on DHT22 -> fixed by REINIT_DRIVER */
        s_dht_corrupted = true;
    } else if (cycle == 26U) {
        /* Scenario 4: Hardware/bus lockup on BMP280 -> fixed by RESET_HW */
        s_bmp_hw_locked = true;
    } else if (cycle == 34U) {
        /* Scenario 5: Rapid repeated fault on LDR -> hits sliding-window budget -> ISOLATED */
        s_ldr_faulty = true;
    }
}

int DHT_Read(float *temperature)
{
    if (s_dht_corrupted) {
        return -1;
    }
    *temperature = 24.5f + (float)(s_cycle % 4U) * 0.4f;
    return 0;
}

int DHT_Reinit(void)
{
    s_dht_corrupted = false;
    return 0;
}

int BMP280_ReadPressure(float *p_hpa)
{
    if (s_bmp_hw_locked) {
        return -2;
    }
    if (s_bmp_transient_fails > 0U) {
        s_bmp_transient_fails--;
        return -2;
    }
    *p_hpa = 1013.0f + (float)(s_cycle % 3U) * 0.25f;
    return 0;
}

int BMP280_Reinit(void)
{
    /* Reinit cannot clear a hardware bus lockup */
    return s_bmp_hw_locked ? -1 : 0;
}

int BMP280_HwReset(void)
{
    s_bmp_hw_locked = false;
    return 0;
}

int HCSR04_ReadDistance(float *dist_cm)
{
    if (s_hcsr_disconnected) {
        return -2;
    }
    *dist_cm = 42.0f + (float)(s_cycle % 4U);
    return 0;
}

int HCSR04_Reinit(void)
{
    return s_hcsr_disconnected ? -1 : 0;
}

int HCSR04_HwReset(void)
{
    return s_hcsr_disconnected ? -1 : 0;
}

int LDR_ReadRaw(float *adc_raw)
{
    if (s_ldr_faulty) {
        return -1;
    }
    *adc_raw = 1800.0f + (float)(s_cycle % 5U) * 40.0f;
    return 0;
}
