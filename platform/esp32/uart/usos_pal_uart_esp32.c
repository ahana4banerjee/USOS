#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "driver/uart.h"
#include <stddef.h>

#define USOS_PAL_UART_PORTS 3U

static bool s_uart_init[USOS_PAL_UART_PORTS];

int usos_pal_uart_init(uint8_t port, uint16_t tx_pin, uint16_t rx_pin, uint32_t baud)
{
    if (port >= USOS_PAL_UART_PORTS || baud == 0U) {
        return USOS_PAL_ERR_INVALID;
    }
    if (usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, tx_pin) != USOS_PAL_OK ||
        usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, rx_pin) != USOS_PAL_OK) {
        return USOS_PAL_ERR_INVALID;
    }

    uart_config_t cfg = {
        .baud_rate = (int)baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    if (!s_uart_init[port]) {
        if (uart_driver_install((uart_port_t)port, 256, 0, 0, NULL, 0) != ESP_OK) {
            return USOS_PAL_ERR_COMM;
        }
    }
    if (uart_param_config((uart_port_t)port, &cfg) != ESP_OK ||
        uart_set_pin((uart_port_t)port, (int)tx_pin, (int)rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    s_uart_init[port] = true;
    return USOS_PAL_OK;
}

int usos_pal_uart_tx(uint8_t port, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (port >= USOS_PAL_UART_PORTS || data == NULL || len == 0U || !s_uart_init[port]) {
        return USOS_PAL_ERR_INVALID;
    }
    int written = uart_write_bytes((uart_port_t)port, data, len);
    return (written == (int)len) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
}

int usos_pal_uart_rx(uint8_t port, uint8_t *data, size_t len, uint32_t timeout_ms)
{
    if (port >= USOS_PAL_UART_PORTS || data == NULL || len == 0U || !s_uart_init[port]) {
        return USOS_PAL_ERR_INVALID;
    }
    int read = uart_read_bytes((uart_port_t)port, data, (uint32_t)len, pdMS_TO_TICKS(timeout_ms));
    if (read < 0) {
        return USOS_PAL_ERR_COMM;
    }
    if (read == 0) {
        return USOS_PAL_ERR_TIMEOUT;
    }
    return USOS_PAL_OK;
}

int usos_pal_uart_recover_bus(uint8_t port)
{
    if (port >= USOS_PAL_UART_PORTS) {
        return USOS_PAL_ERR_INVALID;
    }
    if (!s_uart_init[port]) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }
    return (uart_flush_input((uart_port_t)port) == ESP_OK) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
}
