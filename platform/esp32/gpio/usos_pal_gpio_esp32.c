#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "usos_pal_rtos.h"
#include "driver/gpio.h"
#include <stddef.h>

static gpio_mode_t map_gpio_mode(usos_pal_gpio_mode_t mode)
{
    switch (mode) {
        case USOS_GPIO_MODE_OUTPUT:          return GPIO_MODE_OUTPUT;
        case USOS_GPIO_MODE_INPUT_OUTPUT_OD: return GPIO_MODE_INPUT_OUTPUT_OD;
        case USOS_GPIO_MODE_INPUT:
        default:                             return GPIO_MODE_INPUT;
    }
}

int usos_pal_gpio_config(uint16_t pin, usos_pal_gpio_mode_t mode, bool pullup, bool pulldown)
{
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << (uint32_t)pin),
        .mode = map_gpio_mode(mode),
        .pull_up_en = pullup ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = pulldown ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    return (gpio_config(&cfg) == ESP_OK) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
}

int usos_pal_gpio_read(uint16_t pin, int *out_level)
{
    if (out_level == NULL) {
        return USOS_PAL_ERR_INVALID;
    }
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }
    *out_level = gpio_get_level((gpio_num_t)pin);
    return USOS_PAL_OK;
}

int usos_pal_gpio_write(uint16_t pin, int level)
{
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }
    return (gpio_set_level((gpio_num_t)pin, (uint32_t)(level ? 1 : 0)) == ESP_OK)
               ? USOS_PAL_OK
               : USOS_PAL_ERR_COMM;
}

int usos_pal_gpio_reset(uint16_t pin, uint32_t pulse_ms)
{
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) {
        return rc;
    }
    if (gpio_set_level((gpio_num_t)pin, 0U) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    usos_pal_delay_ms(pulse_ms);
    if (gpio_set_level((gpio_num_t)pin, 1U) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    return USOS_PAL_OK;
}
