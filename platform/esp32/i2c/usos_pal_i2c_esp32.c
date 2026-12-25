#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include <stddef.h>

#define USOS_PAL_I2C_PORTS 2U

typedef struct {
    i2c_master_bus_handle_t bus;
    uint16_t sda_pin;
    uint16_t scl_pin;
    uint32_t freq_hz;
    bool initialized;
} pal_i2c_port_t;

static pal_i2c_port_t s_i2c[USOS_PAL_I2C_PORTS];

static int map_esp_err(esp_err_t err)
{
    if (err == ESP_OK) {
        return USOS_PAL_OK;
    }
    if (err == ESP_ERR_TIMEOUT) {
        return USOS_PAL_ERR_TIMEOUT;
    }
    return USOS_PAL_ERR_COMM;
}

int usos_pal_i2c_init(uint8_t port, uint16_t sda_pin, uint16_t scl_pin, uint32_t freq_hz)
{
    if (port >= USOS_PAL_I2C_PORTS) {
        return USOS_PAL_ERR_INVALID;
    }
    if (usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, sda_pin) != USOS_PAL_OK ||
        usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, scl_pin) != USOS_PAL_OK) {
        return USOS_PAL_ERR_INVALID;
    }
    if (s_i2c[port].initialized && s_i2c[port].bus != NULL) {
        return USOS_PAL_OK;
    }

    i2c_master_bus_config_t cfg = {
        .i2c_port = (i2c_port_num_t)port,
        .sda_io_num = (gpio_num_t)sda_pin,
        .scl_io_num = (gpio_num_t)scl_pin,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7U,
        .flags.enable_internal_pullup = true
    };
    if (i2c_new_master_bus(&cfg, &s_i2c[port].bus) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    s_i2c[port].sda_pin = sda_pin;
    s_i2c[port].scl_pin = scl_pin;
    s_i2c[port].freq_hz = (freq_hz > 0U) ? freq_hz : 100000U;
    s_i2c[port].initialized = true;
    return USOS_PAL_OK;
}

int usos_pal_i2c_tx(uint8_t port, uint8_t addr, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    if (port >= USOS_PAL_I2C_PORTS || data == NULL || len == 0U || !s_i2c[port].initialized) {
        return USOS_PAL_ERR_INVALID;
    }
    i2c_device_config_t dcfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = s_i2c[port].freq_hz
    };
    i2c_master_dev_handle_t dev = NULL;
    if (i2c_master_bus_add_device(s_i2c[port].bus, &dcfg, &dev) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    esp_err_t err = i2c_master_transmit(dev, data, len, (int)timeout_ms);
    (void)i2c_master_bus_rm_device(dev);
    return map_esp_err(err);
}

int usos_pal_i2c_rx(uint8_t port, uint8_t addr, uint8_t *data, size_t len, uint32_t timeout_ms)
{
    if (port >= USOS_PAL_I2C_PORTS || data == NULL || len == 0U || !s_i2c[port].initialized) {
        return USOS_PAL_ERR_INVALID;
    }
    i2c_device_config_t dcfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = s_i2c[port].freq_hz
    };
    i2c_master_dev_handle_t dev = NULL;
    if (i2c_master_bus_add_device(s_i2c[port].bus, &dcfg, &dev) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    esp_err_t err = i2c_master_receive(dev, data, len, (int)timeout_ms);
    (void)i2c_master_bus_rm_device(dev);
    return map_esp_err(err);
}

int usos_pal_i2c_tx_rx(uint8_t port, uint8_t addr, const uint8_t *tx, size_t tx_len,
                       uint8_t *rx, size_t rx_len, uint32_t timeout_ms)
{
    if (port >= USOS_PAL_I2C_PORTS || tx == NULL || tx_len == 0U ||
        rx == NULL || rx_len == 0U || !s_i2c[port].initialized) {
        return USOS_PAL_ERR_INVALID;
    }
    i2c_device_config_t dcfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = s_i2c[port].freq_hz
    };
    i2c_master_dev_handle_t dev = NULL;
    if (i2c_master_bus_add_device(s_i2c[port].bus, &dcfg, &dev) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }
    esp_err_t err = i2c_master_transmit_receive(dev, tx, tx_len, rx, rx_len, (int)timeout_ms);
    (void)i2c_master_bus_rm_device(dev);
    return map_esp_err(err);
}

int usos_pal_i2c_probe(uint8_t port, uint8_t addr)
{
    if (port >= USOS_PAL_I2C_PORTS || !s_i2c[port].initialized || s_i2c[port].bus == NULL) {
        return USOS_PAL_ERR_INVALID;
    }
    return map_esp_err(i2c_master_probe(s_i2c[port].bus, addr, 50));
}

int usos_pal_i2c_recover_bus(uint8_t port)
{
    if (port >= USOS_PAL_I2C_PORTS) {
        return USOS_PAL_ERR_INVALID;
    }
    if (s_i2c[port].initialized && s_i2c[port].bus != NULL) {
        esp_err_t err = i2c_master_bus_reset(s_i2c[port].bus);
        return (err == ESP_OK) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
    }
    return USOS_PAL_ERR_UNSUPPORTED;
}
