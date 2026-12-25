#include "usos_pal_hw.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include <stddef.h>

extern int usos_pal_i2c_recover_bus(uint8_t port);
extern int usos_pal_spi_recover_bus(uint8_t host);
extern int usos_pal_uart_recover_bus(uint8_t port);

void usos_pal_delay_us(uint32_t us)
{
    esp_rom_delay_us(us);
}

int usos_pal_bus_recover(usos_bus_type_t bus, uint8_t port)
{
    switch (bus) {
        case USOS_BUS_I2C:
            return usos_pal_i2c_recover_bus(port);
        case USOS_BUS_SPI:
            return usos_pal_spi_recover_bus(port);
        case USOS_BUS_UART:
            return usos_pal_uart_recover_bus(port);
        case USOS_BUS_GPIO:
        case USOS_BUS_ADC:
        case USOS_BUS_1WIRE:
        default:
            /* GPIO/ADC/1-Wire do not have a shared controller bus reset */
            return USOS_PAL_ERR_UNSUPPORTED;
    }
}

int usos_pal_wdt_init(uint32_t timeout_ms)
{
    if (timeout_ms == 0U) {
        return USOS_PAL_ERR_INVALID;
    }
    esp_task_wdt_config_t cfg = {
        .timeout_ms = timeout_ms,
        .idle_core_mask = 0U,
        .trigger_panic = false
    };
    esp_err_t err = esp_task_wdt_reconfigure(&cfg);
    if (err == ESP_ERR_INVALID_STATE) {
        err = esp_task_wdt_init(&cfg);
    }
    return (err == ESP_OK) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
}

int usos_pal_wdt_feed(void)
{
    esp_err_t err = esp_task_wdt_reset();
    if (err == ESP_ERR_NOT_FOUND || err == ESP_ERR_INVALID_STATE) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }
    return (err == ESP_OK) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
}

int usos_pal_wdt_status(void)
{
    esp_err_t err = esp_task_wdt_status(NULL);
    if (err == ESP_OK) {
        return USOS_PAL_OK;
    }
    if (err == ESP_ERR_NOT_FOUND || err == ESP_ERR_INVALID_STATE) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }
    return USOS_PAL_ERR_COMM;
}

int usos_pal_hw_reset(void)
{
    /* Performs full SoC software reset; does not return */
    esp_restart();
    return USOS_PAL_OK;
}

int usos_pal_task_restart_safe(uint8_t sensor_index)
{
    /* Arbitrary task deletion/restart in FreeRTOS is unsafe without handle ownership */
    (void)sensor_index;
    return USOS_PAL_ERR_UNSUPPORTED;
}
