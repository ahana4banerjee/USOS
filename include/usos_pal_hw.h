#ifndef USOS_PAL_HW_H
#define USOS_PAL_HW_H

#include "usos_types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USOS_PAL_OK              0
#define USOS_PAL_ERR_INVALID    -1
#define USOS_PAL_ERR_UNSUPPORTED -2
#define USOS_PAL_ERR_TIMEOUT    -3
#define USOS_PAL_ERR_COMM       -4
#define USOS_PAL_ERR_BUSY       -5

typedef enum {
    USOS_GPIO_MODE_INPUT = 0,
    USOS_GPIO_MODE_OUTPUT,
    USOS_GPIO_MODE_INPUT_OUTPUT_OD
} usos_pal_gpio_mode_t;

/* --- GPIO --- */
int usos_pal_gpio_config(uint16_t pin, usos_pal_gpio_mode_t mode, bool pullup, bool pulldown);
int usos_pal_gpio_read(uint16_t pin, int *out_level);
int usos_pal_gpio_write(uint16_t pin, int level);
int usos_pal_gpio_reset(uint16_t pin, uint32_t pulse_ms);

/* --- ADC --- */
int usos_pal_adc_init(uint8_t unit, uint8_t channel);
int usos_pal_adc_read_raw(uint8_t unit, uint8_t channel, int *out_raw);

/* --- I2C --- */
int usos_pal_i2c_init(uint8_t port, uint16_t sda_pin, uint16_t scl_pin, uint32_t freq_hz);
int usos_pal_i2c_tx(uint8_t port, uint8_t addr, const uint8_t *data, size_t len, uint32_t timeout_ms);
int usos_pal_i2c_rx(uint8_t port, uint8_t addr, uint8_t *data, size_t len, uint32_t timeout_ms);
int usos_pal_i2c_tx_rx(uint8_t port, uint8_t addr, const uint8_t *tx, size_t tx_len,
                       uint8_t *rx, size_t rx_len, uint32_t timeout_ms);
int usos_pal_i2c_probe(uint8_t port, uint8_t addr);

/* --- SPI --- */
int usos_pal_spi_init(uint8_t host, uint16_t mosi_pin, uint16_t miso_pin, uint16_t sclk_pin);
int usos_pal_spi_transfer(uint8_t host, uint16_t cs_pin, const uint8_t *tx, uint8_t *rx, size_t len);

/* --- UART --- */
int usos_pal_uart_init(uint8_t port, uint16_t tx_pin, uint16_t rx_pin, uint32_t baud);
int usos_pal_uart_tx(uint8_t port, const uint8_t *data, size_t len, uint32_t timeout_ms);
int usos_pal_uart_rx(uint8_t port, uint8_t *data, size_t len, uint32_t timeout_ms);

/* --- 1-Wire --- */
int usos_pal_onewire_reset(uint16_t pin, bool *out_presence);
int usos_pal_onewire_write_byte(uint16_t pin, uint8_t byte);
int usos_pal_onewire_read_byte(uint16_t pin, uint8_t *out_byte);

/* --- Timing, Recovery, Reset & Watchdog --- */
void usos_pal_delay_us(uint32_t us);
int usos_pal_bus_recover(usos_bus_type_t bus, uint8_t port);
int usos_pal_wdt_init(uint32_t timeout_ms);
int usos_pal_wdt_feed(void);
int usos_pal_wdt_status(void);
int usos_pal_hw_reset(void);
int usos_pal_task_restart_safe(uint8_t sensor_index);

#ifdef __cplusplus
}
#endif

#endif /* USOS_PAL_HW_H */
