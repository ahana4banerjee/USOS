#include "hcsr04_driver.h"
#include "sensor_driver_types.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include <stdbool.h>
#include <stddef.h>

#define HCSR04_ECHO_TIMEOUT_US 30000

static hcsr04_config_t s_cfg = {
    .trig_gpio = GPIO_NUM_5,
    .echo_gpio = GPIO_NUM_18
};
static bool s_initialized = false;

int hcsr04_driver_init(const hcsr04_config_t *cfg)
{
    if (cfg != NULL) {
        s_cfg = *cfg;
    }

    gpio_config_t trig_cfg = {
        .pin_bit_mask = (1ULL << (uint32_t)s_cfg.trig_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config_t echo_cfg = {
        .pin_bit_mask = (1ULL << (uint32_t)s_cfg.echo_gpio),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    if (gpio_config(&trig_cfg) != ESP_OK || gpio_config(&echo_cfg) != ESP_OK) {
        s_initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    gpio_set_level(s_cfg.trig_gpio, 0);
    s_initialized = true;
    return SENSOR_DRV_OK;
}

int hcsr04_driver_reinit(void)
{
    gpio_reset_pin(s_cfg.trig_gpio);
    gpio_reset_pin(s_cfg.echo_gpio);
    return hcsr04_driver_init(NULL);
}

int hcsr04_driver_read(float *out_distance_cm)
{
    if (out_distance_cm == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!s_initialized && hcsr04_driver_init(NULL) != SENSOR_DRV_OK) {
        return SENSOR_DRV_ERR_COMM;
    }

    /* 10 us trigger pulse */
    gpio_set_level(s_cfg.trig_gpio, 0);
    esp_rom_delay_us(2);
    gpio_set_level(s_cfg.trig_gpio, 1);
    esp_rom_delay_us(10);
    gpio_set_level(s_cfg.trig_gpio, 0);

    /* Wait for ECHO rising edge with bounded timeout */
    int64_t wait_start = esp_timer_get_time();
    while (gpio_get_level(s_cfg.echo_gpio) == 0) {
        if ((esp_timer_get_time() - wait_start) > HCSR04_ECHO_TIMEOUT_US) {
            return SENSOR_DRV_ERR_TIMEOUT;
        }
    }

    /* Measure ECHO HIGH pulse width with bounded timeout */
    int64_t echo_start = esp_timer_get_time();
    while (gpio_get_level(s_cfg.echo_gpio) == 1) {
        if ((esp_timer_get_time() - echo_start) > HCSR04_ECHO_TIMEOUT_US) {
            return SENSOR_DRV_ERR_TIMEOUT;
        }
    }
    int64_t duration_us = esp_timer_get_time() - echo_start;

    float distance_cm = ((float)duration_us * 0.0343f) * 0.5f;
    if (distance_cm < 2.0f || distance_cm > 450.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_distance_cm = distance_cm;
    return SENSOR_DRV_OK;
}
