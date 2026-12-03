#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_adaptive.h"
#include "usos_fault_history.h"
#include "usos_registry.h"

extern void Stage6_SetCycle(uint32_t cycle);
extern void Stage6_GetTxCounts(uint32_t *dht, uint32_t *bmp, uint32_t *hcsr, uint32_t *ldr);

extern int DHT_Read(float *temperature);
extern int BMP280_ReadPressure(float *p_hpa);
extern int HCSR04_ReadDistance(float *dist_cm);
extern int LDR_ReadRaw(float *adc_raw);

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-stage6-adaptive",
    .sensors = {
        USOS_SENSOR_DHT22("dht22",
            .min_rate_ms = 500U,
            .max_rate_ms = 4000U,
            .adaptive_allowed = true,
            .cache_enabled = true,
            .wrapped_symbol = "DHT_Read"
        ),
        USOS_SENSOR_BMP280("bmp280",
            .min_rate_ms = 500U,
            .max_rate_ms = 4000U,
            .adaptive_allowed = true,
            .cache_enabled = true,
            .wrapped_symbol = "BMP280_ReadPressure"
        ),
        USOS_SENSOR_HCSR04("hcsr04",
            .min_rate_ms = 200U,
            .max_rate_ms = 5000U,
            .required_rate_ms = 1000U,
            .adaptive_allowed = false,
            .cache_enabled = false,
            .wrapped_symbol = "HCSR04_ReadDistance"
        ),
        USOS_SENSOR_LDR("ldr",
            .min_rate_ms = 500U,
            .max_rate_ms = 4000U,
            .adaptive_allowed = true,
            .cache_enabled = true,
            .wrapped_symbol = "LDR_ReadRaw"
        )
    }
);

extern int __real_DHT_Read(float *);
extern int __real_BMP280_ReadPressure(float *);
extern int __real_HCSR04_ReadDistance(float *);
extern int __real_LDR_ReadRaw(float *);

static int tramp_dht(float *v, void *c)  { (void)c; return __real_DHT_Read(v); }
static int tramp_bmp(float *v, void *c)  { (void)c; return __real_BMP280_ReadPressure(v); }
static int tramp_hc(float *v, void *c)   { (void)c; return __real_HCSR04_ReadDistance(v); }
static int tramp_ldr(float *v, void *c)  { (void)c; return __real_LDR_ReadRaw(v); }

int __wrap_DHT_Read(float *v)            { return usos_wrap_dispatch("DHT_Read", tramp_dht, NULL, v); }
int __wrap_BMP280_ReadPressure(float *v) { return usos_wrap_dispatch("BMP280_ReadPressure", tramp_bmp, NULL, v); }
int __wrap_HCSR04_ReadDistance(float *v) { return usos_wrap_dispatch("HCSR04_ReadDistance", tramp_hc, NULL, v); }
int __wrap_LDR_ReadRaw(float *v)         { return usos_wrap_dispatch("LDR_ReadRaw", tramp_ldr, NULL, v); }

static void print_stage6_status(uint32_t cycle, uint32_t calls)
{
    uint32_t tx_d = 0, tx_b = 0, tx_h = 0, tx_l = 0;
    Stage6_GetTxCounts(&tx_d, &tx_b, &tx_h, &tx_l);

    const usos_adaptive_sensor_state_t *a0 = usos_adaptive_get_sensor(0U);
    const usos_adaptive_sensor_state_t *a1 = usos_adaptive_get_sensor(1U);
    const usos_adaptive_sensor_state_t *a2 = usos_adaptive_get_sensor(2U);
    const usos_adaptive_sensor_state_t *a3 = usos_adaptive_get_sensor(3U);

    const usos_sensor_entry_t *e0 = usos_registry_get(0U);
    const usos_sensor_entry_t *e1 = usos_registry_get(1U);
    const usos_sensor_entry_t *e3 = usos_registry_get(3U);

    printf("[STAGE6 cyc=%lu calls=%lu] DHT=%lums(%s,tx=%lu,hit=%lu) BMP=%lums(%s,tx=%lu,hit=%lu,miss=%lu) HCSR=%lums(%s,tx=%lu) LDR=%lums(%s,tx=%lu,hit=%lu) traces=%lu faults=%lu\n",
           (unsigned long)cycle,
           (unsigned long)calls,
           (unsigned long)(a0 ? a0->current_interval_ms : 0U), a0 ? usos_adaptive_mode_str(a0->mode) : "?", (unsigned long)tx_d, (unsigned long)(e0 ? e0->cache_hits : 0U),
           (unsigned long)(a1 ? a1->current_interval_ms : 0U), a1 ? usos_adaptive_mode_str(a1->mode) : "?", (unsigned long)tx_b, (unsigned long)(e1 ? e1->cache_hits : 0U), (unsigned long)(e1 ? e1->cache_misses : 0U),
           (unsigned long)(a2 ? a2->current_interval_ms : 0U), a2 ? usos_adaptive_mode_str(a2->mode) : "?", (unsigned long)tx_h,
           (unsigned long)(a3 ? a3->current_interval_ms : 0U), a3 ? usos_adaptive_mode_str(a3->mode) : "?", (unsigned long)tx_l, (unsigned long)(e3 ? e3->cache_hits : 0U),
           (unsigned long)usos_adaptive_trace_total(),
           (unsigned long)usos_fault_history_total_recorded());
}

void app_main(void)
{
    uint32_t cycle = 0U;
    while (1) {
        Stage6_SetCycle(cycle);

        /* Scenario C: invalidate BMP280 cache at fault window start so diagnostic read reaches driver */
        if (cycle == 54U) {
            usos_registry_invalidate_cache(1U);
        }

        float t = 0.0f, p = 0.0f, d = 0.0f, l = 0.0f;
        (void)DHT_Read(&t);
        (void)BMP280_ReadPressure(&p);
        (void)HCSR04_ReadDistance(&d);
        (void)LDR_ReadRaw(&l);

        if ((cycle % 2U) == 0U) {
            print_stage6_status(cycle, cycle + 1U);
        }

        cycle++;
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
