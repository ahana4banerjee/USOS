#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include <stddef.h>

static portMUX_TYPE s_ow_mux = portMUX_INITIALIZER_UNLOCKED;

int usos_pal_onewire_reset(uint16_t pin, bool *out_presence)
{
    if (out_presence == NULL) {
        return USOS_PAL_ERR_INVALID;
    }
    int rc = usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }

    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLUP_ONLY);

    portENTER_CRITICAL(&s_ow_mux);
    gpio_set_level((gpio_num_t)pin, 0U);
    esp_rom_delay_us(480U);
    gpio_set_level((gpio_num_t)pin, 1U);
    esp_rom_delay_us(70U);
    int level = gpio_get_level((gpio_num_t)pin);
    portEXIT_CRITICAL(&s_ow_mux);

    esp_rom_delay_us(410U);
    *out_presence = (level == 0);
    return *out_presence ? USOS_PAL_OK : USOS_PAL_ERR_TIMEOUT;
}

int usos_pal_onewire_write_byte(uint16_t pin, uint8_t byte)
{
    int rc = usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }

    portENTER_CRITICAL(&s_ow_mux);
    for (int i = 0; i < 8; ++i) {
        uint8_t bit = (byte >> i) & 0x01U;
        gpio_set_level((gpio_num_t)pin, 0U);
        if (bit != 0U) {
            esp_rom_delay_us(6U);
            gpio_set_level((gpio_num_t)pin, 1U);
            esp_rom_delay_us(64U);
        } else {
            esp_rom_delay_us(60U);
            gpio_set_level((gpio_num_t)pin, 1U);
            esp_rom_delay_us(10U);
        }
    }
    portEXIT_CRITICAL(&s_ow_mux);
    return USOS_PAL_OK;
}

int usos_pal_onewire_read_byte(uint16_t pin, uint8_t *out_byte)
{
    if (out_byte == NULL) {
        return USOS_PAL_ERR_INVALID;
    }
    int rc = usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }

    uint8_t val = 0U;
    portENTER_CRITICAL(&s_ow_mux);
    for (int i = 0; i < 8; ++i) {
        gpio_set_level((gpio_num_t)pin, 0U);
        esp_rom_delay_us(3U);
        gpio_set_level((gpio_num_t)pin, 1U);
        esp_rom_delay_us(10U);
        if (gpio_get_level((gpio_num_t)pin) != 0) {
            val |= (uint8_t)(1U << i);
        }
        esp_rom_delay_us(53U);
    }
    portEXIT_CRITICAL(&s_ow_mux);

    *out_byte = val;
    return USOS_PAL_OK;
}
