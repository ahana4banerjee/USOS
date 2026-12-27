#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "drivers.h"

static uint8_t measure_cpu_percent(uint16_t *out_tasks)
{
    static TaskStatus_t buf[24];
    uint32_t total_runtime = 0;
    UBaseType_t n = uxTaskGetSystemState(buf, 24, &total_runtime);
    *out_tasks = (uint16_t)uxTaskGetNumberOfTasks();
    if (n == 0 || total_runtime == 0) return 255;

    uint32_t idle_pct = 0;
    for (UBaseType_t i = 0; i < n; ++i) {
        if (strncmp(buf[i].pcTaskName, "IDLE", 4) == 0) {
            idle_pct += (uint32_t)(((uint64_t)buf[i].ulRunTimeCounter * 100ULL) / total_runtime);
        }
    }
    return (idle_pct > 100U) ? 0U : (uint8_t)(100U - idle_pct);
}

void app_main(void)
{
    conv_drivers_init_all();

    while (1) {
        float t = 0.0f, h = 0.0f, p = 0.0f, bt = 0.0f;
        float ax = 0.0f, ay = 0.0f, az = 0.0f, gx = 0.0f, gy = 0.0f, gz = 0.0f, mt = 0.0f;
        float d = 0.0f, ldr = 0.0f, ntc = 0.0f, mqv = 0.0f, potp = 0.0f;
        int32_t mqr = 0, potr = 0, jx = 0, jy = 0, uid = 0;
        bool pir = false, jbtn = false, card = false, btn = false;

        int r0  = conv_dht22_read(&t, &h);
        int r1  = conv_bmp180_read(&p, &bt);
        int r2  = conv_mpu6050_read(&ax, &ay, &az, &gx, &gy, &gz, &mt);
        int r3  = conv_hcsr04_read(&d);
        int r4  = conv_pir_read(&pir);
        int r5  = conv_ldr_read(&ldr);
        int r6  = conv_ntc_read(&ntc);
        int r7  = conv_mq2_read(&mqr, &mqv);
        int r8  = conv_pot_read(&potr, &potp);
        int r9  = conv_joystick_read(&jx, &jy, &jbtn);
        int r10 = conv_mfrc522_read(&card, &uid);
        int r11 = conv_pushbutton_read(&btn);

        printf("\n=== BASELINE (NO USOS) SENSOR VALUES (12 SENSORS) ===\n");
        printf("  [ 0] dht22_main     (rc=%d): temperature=%.2fC humidity=%.2f%%\n", r0, t, h);
        printf("  [ 1] bmp180_main    (rc=%d): pressure=%.2fhPa temperature=%.2fC\n", r1, p, bt);
        printf("  [ 2] mpu6050_main   (rc=%d): ax=%.2f ay=%.2f az=%.2f gx=%.2f gy=%.2f gz=%.2f temp=%.2fC\n", r2, ax, ay, az, gx, gy, gz, mt);
        printf("  [ 3] hcsr04_main    (rc=%d): distance=%.2fcm\n", r3, d);
        printf("  [ 4] pir_main       (rc=%d): motion=%d\n", r4, pir ? 1 : 0);
        printf("  [ 5] ldr_main       (rc=%d): adc_raw=%.2f\n", r5, ldr);
        printf("  [ 6] ntc_main       (rc=%d): temperature=%.2fC\n", r6, ntc);
        printf("  [ 7] mq2_main       (rc=%d): adc_raw=%ld voltage=%.2fV\n", r7, (long)mqr, mqv);
        printf("  [ 8] pot_main       (rc=%d): adc_raw=%ld percent=%.2f%%\n", r8, (long)potr, potp);
        printf("  [ 9] joy_main       (rc=%d): x=%ld y=%ld btn=%d\n", r9, (long)jx, (long)jy, jbtn ? 1 : 0);
        printf("  [10] mfrc522_main   (rc=%d): card=%d uid=%ld\n", r10, card ? 1 : 0, (long)uid);
        printf("  [11] btn_main       (rc=%d): pressed=%d\n", r11, btn ? 1 : 0);

        uint16_t tasks = 0;
        uint8_t cpu = measure_cpu_percent(&tasks);
        printf("[BASELINE_NO_USOS] tasks=%u cpu=%u%% heap=%luB(min=%luB)\n",
               (unsigned)tasks, (unsigned)cpu,
               (unsigned long)esp_get_free_heap_size(),
               (unsigned long)esp_get_minimum_free_heap_size());

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
