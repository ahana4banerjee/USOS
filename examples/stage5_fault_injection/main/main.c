#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_recovery.h"
#include "usos_health_engine.h"

extern void Stage5_SetCycle(uint32_t cycle);

extern int DHT_Read(float *temperature);
extern int DHT_Reinit(void);
extern int BMP280_ReadPressure(float *p_hpa);
extern int BMP280_Reinit(void);
extern int BMP280_HwReset(void);
extern int HCSR04_ReadDistance(float *dist_cm);
extern int HCSR04_Reinit(void);
extern int HCSR04_HwReset(void);
extern int LDR_ReadRaw(float *adc_raw);

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-stage5-fault-injection",
    .sensors = {
        USOS_SENSOR_DHT22("dht22",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .wrapped_symbol = "DHT_Read",
            .reinit_fn = DHT_Reinit
        ),
        USOS_SENSOR_BMP280("bmp280",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .wrapped_symbol = "BMP280_ReadPressure",
            .reinit_fn = BMP280_Reinit,
            .hw_reset_fn = BMP280_HwReset
        ),
        USOS_SENSOR_HCSR04("hcsr04",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
            .wrapped_symbol = "HCSR04_ReadDistance",
            .reinit_fn = HCSR04_Reinit,
            .hw_reset_fn = HCSR04_HwReset
        ),
        USOS_SENSOR_LDR("ldr",
            .min_rate_ms = 500U,
            .max_rate_ms = 5000U,
            .adaptive_allowed = true,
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

static void print_stage5_status(uint32_t cycle)
{
    const usos_recovery_ctx_t *r0 = usos_recovery_get_ctx(0U);
    const usos_recovery_ctx_t *r1 = usos_recovery_get_ctx(1U);
    const usos_recovery_ctx_t *r2 = usos_recovery_get_ctx(2U);
    const usos_recovery_ctx_t *r3 = usos_recovery_get_ctx(3U);
    printf("[STAGE5 cyc=%lu] DHT=%s(%s) BMP=%s(%s) HCSR=%s(%s) LDR=%s(%s)\n",
           (unsigned long)cycle,
           usos_recovery_state_str(r0->state), usos_recovery_tier_str(r0->current_tier),
           usos_recovery_state_str(r1->state), usos_recovery_tier_str(r1->current_tier),
           usos_recovery_state_str(r2->state), usos_recovery_tier_str(r2->current_tier),
           usos_recovery_state_str(r3->state), usos_recovery_tier_str(r3->current_tier));
}

void app_main(void)
{
    uint32_t cycle = 0U;
    while (1) {
        Stage5_SetCycle(cycle);

        float t = 0.0f, p = 0.0f, d = 0.0f, l = 0.0f;
        int rc_t = DHT_Read(&t);
        int rc_p = BMP280_ReadPressure(&p);
        int rc_d = HCSR04_ReadDistance(&d);
        int rc_l = LDR_ReadRaw(&l);

        printf("[APP cyc=%lu] DHT(rc=%d,%.1fC) BMP(rc=%d,%.2fhPa) HCSR(rc=%d,%.1fcm) LDR(rc=%d,%.0f)\n",
               (unsigned long)cycle, rc_t, t, rc_p, p, rc_d, d, rc_l, l);
        print_stage5_status(cycle);

        cycle++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
