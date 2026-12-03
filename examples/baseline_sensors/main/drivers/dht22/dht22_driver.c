#include "dht22_driver.h"
#include "sensor_driver_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include <stdbool.h>
#include <stddef.h>

static dht22_config_t s_cfg = { .data_gpio = GPIO_NUM_4 };
static bool s_initialized = false;
static float s_last_humidity = 0.0f;
static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

static int wait_level(gpio_num_t pin, int level, int64_t timeout_us, int64_t *out_dur_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) != level) {
        if ((esp_timer_get_time() - start) > timeout_us) {
            return SENSOR_DRV_ERR_TIMEOUT;
        }
    }
    if (out_dur_us != NULL) {
        *out_dur_us = esp_timer_get_time() - start;
    }
    return SENSOR_DRV_OK;
}

int dht22_driver_init(const dht22_config_t *cfg)
{
    if (cfg != NULL) {
        s_cfg = *cfg;
    }

    gpio_config_t io = {
        .pin_bit_mask = (1ULL << (uint32_t)s_cfg.data_gpio),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    if (gpio_config(&io) != ESP_OK) {
        s_initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    gpio_set_level(s_cfg.data_gpio, 1);
    s_initialized = true;
    return SENSOR_DRV_OK;
}

int dht22_driver_reinit(void)
{
    gpio_reset_pin(s_cfg.data_gpio);
    return dht22_driver_init(NULL);
}

int dht22_driver_read(float *out_temp_c, float *out_humidity_pct)
{
    if (out_temp_c == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!s_initialized && dht22_driver_init(NULL) != SENSOR_DRV_OK) {
        return SENSOR_DRV_ERR_COMM;
    }

    uint8_t data[5] = {0};

    /* Host start signal: pull low >= 1 ms, then release high */
    gpio_set_direction(s_cfg.data_gpio, GPIO_MODE_OUTPUT_OD);
    gpio_set_level(s_cfg.data_gpio, 0);
    esp_rom_delay_us(1200);
    gpio_set_level(s_cfg.data_gpio, 1);
    gpio_set_direction(s_cfg.data_gpio, GPIO_MODE_INPUT);
    esp_rom_delay_us(30);

    portENTER_CRITICAL(&s_dht_mux);

    /* Sensor response: ~80 us LOW followed by ~80 us HIGH */
    if (wait_level(s_cfg.data_gpio, 0, 200, NULL) != SENSOR_DRV_OK ||
        wait_level(s_cfg.data_gpio, 1, 150, NULL) != SENSOR_DRV_OK ||
        wait_level(s_cfg.data_gpio, 0, 150, NULL) != SENSOR_DRV_OK) {
        portEXIT_CRITICAL(&s_dht_mux);
        return SENSOR_DRV_ERR_TIMEOUT;
    }

    /* Read 40 bits (5 bytes, MSB first) */
    for (int i = 0; i < 40; ++i) {
        if (wait_level(s_cfg.data_gpio, 1, 120, NULL) != SENSOR_DRV_OK) {
            portEXIT_CRITICAL(&s_dht_mux);
            return SENSOR_DRV_ERR_TIMEOUT;
        }
        int64_t high_us = 0;
        if (wait_level(s_cfg.data_gpio, 0, 140, &high_us) != SENSOR_DRV_OK) {
            portEXIT_CRITICAL(&s_dht_mux);
            return SENSOR_DRV_ERR_TIMEOUT;
        }
        data[i / 8] <<= 1;
        if (high_us > 45) {
            data[i / 8] |= 1U;
        }
    }

    portEXIT_CRITICAL(&s_dht_mux);

    uint8_t checksum = (uint8_t)((data[0] + data[1] + data[2] + data[3]) & 0xFFU);
    if (checksum != data[4]) {
        return SENSOR_DRV_ERR_COMM;
    }

    uint16_t raw_hum = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
    uint16_t raw_temp = (uint16_t)(((uint16_t)(data[2] & 0x7FU) << 8) | data[3]);

    float hum = (float)raw_hum * 0.1f;
    float temp = (float)raw_temp * 0.1f;
    if ((data[2] & 0x80U) != 0U) {
        temp = -temp;
    }

    if (temp < -40.0f || temp > 80.0f || hum < 0.0f || hum > 100.0f) {
        return SENSOR_DRV_ERR_RANGE;
    }

    *out_temp_c = temp;
    s_last_humidity = hum;
    if (out_humidity_pct != NULL) {
        *out_humidity_pct = hum;
    }
    return SENSOR_DRV_OK;
}

float dht22_driver_last_humidity(void)
{
    return s_last_humidity;
}
