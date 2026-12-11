#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_reliability.h"

int DHT_Read(float *temperature);
int BMP280_ReadPressure(float *pressure_hpa);
int HCSR04_ReadDistance(float *distance_cm);
int LDR_ReadRaw(float *adc_raw);
void Stage4_SetCycle(uint32_t cycle);

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-stage4-fault-demo",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main", .address_or_pin = 4,
                          .min_rate_ms = 500, .max_rate_ms = 5000,
                          .adaptive_allowed = true, .wrapped_symbol = "DHT_Read"),
        USOS_SENSOR_BMP280("bmp_env", .bus_port = 0, .address_or_pin = 0x76,
                           .min_rate_ms = 500, .max_rate_ms = 5000,
                           .adaptive_allowed = true, .wrapped_symbol = "BMP280_ReadPressure"),
        USOS_SENSOR_HCSR04("ultrasonic", .address_or_pin = 5,
                           .min_rate_ms = 500, .max_rate_ms = 2000,
                           .adaptive_allowed = false, .required_rate_ms = 1000,
                           .wrapped_symbol = "HCSR04_ReadDistance"),
        USOS_SENSOR_LDR("ldr_light", .address_or_pin = 34,
                        .min_rate_ms = 500, .max_rate_ms = 5000,
                        .adaptive_allowed = true, .wrapped_symbol = "LDR_ReadRaw")
    }
);

static void print_stage4_report(uint32_t cycle)
{
    const usos_system_health_t *sys = usos_health_engine_get_system();
    printf("[STAGE4 cyc=%lu] SYS=%s(%u) [comm=%u val=%u lat=%u fresh=%u rt=%u mem=%u] faults=%lu\n",
           (unsigned long)cycle,
           usos_health_state_str(sys->state),
           (unsigned)sys->score,
           (unsigned)sys->factors.comm_success_score,
           (unsigned)sys->factors.validity_score,
           (unsigned)sys->factors.latency_score,
           (unsigned)sys->factors.freshness_score,
           (unsigned)sys->factors.runtime_score,
           (unsigned)sys->factors.memory_score,
           (unsigned long)usos_fault_history_count());
}

void app_main(void)
{
    float t = 0.0f, p = 0.0f, d = 0.0f, l = 0.0f;

    for (uint32_t cycle = 0U;; ++cycle) {
        Stage4_SetCycle(cycle % 30U);

        DHT_Read(&t);
        BMP280_ReadPressure(&p);
        HCSR04_ReadDistance(&d);
        LDR_ReadRaw(&l);

        vTaskDelay(pdMS_TO_TICKS(1000));
        print_stage4_report(cycle);
    }
}
