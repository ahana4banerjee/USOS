#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "driver/spi_master.h"
#include <stddef.h>
#include <string.h>

#define USOS_PAL_SPI_HOSTS 3U

static bool s_spi_init[USOS_PAL_SPI_HOSTS];

static spi_host_device_t map_host(uint8_t host)
{
    switch (host) {
        case 0U: return SPI1_HOST;
        case 1U: return SPI2_HOST;
        case 2U: return SPI3_HOST;
        default: return SPI2_HOST;
    }
}

int usos_pal_spi_init(uint8_t host, uint16_t mosi_pin, uint16_t miso_pin, uint16_t sclk_pin)
{
    if (host >= USOS_PAL_SPI_HOSTS) {
        return USOS_PAL_ERR_INVALID;
    }
    if (usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, mosi_pin) != USOS_PAL_OK ||
        usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, sclk_pin) != USOS_PAL_OK) {
        return USOS_PAL_ERR_INVALID;
    }
    if (s_spi_init[host]) {
        return USOS_PAL_OK;
    }

    spi_bus_config_t bcfg = {
        .mosi_io_num = (int)mosi_pin,
        .miso_io_num = (int)miso_pin,
        .sclk_io_num = (int)sclk_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 256
    };
    esp_err_t err = spi_bus_initialize(map_host(host), &bcfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return USOS_PAL_ERR_COMM;
    }
    s_spi_init[host] = true;
    return USOS_PAL_OK;
}

int usos_pal_spi_transfer(uint8_t host, uint16_t cs_pin, const uint8_t *tx, uint8_t *rx, size_t len)
{
    if (host >= USOS_PAL_SPI_HOSTS || len == 0U || (tx == NULL && rx == NULL) || !s_spi_init[host]) {
        return USOS_PAL_ERR_INVALID;
    }

    spi_device_interface_config_t dcfg = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = (int)cs_pin,
        .queue_size = 1
    };
    spi_device_handle_t dev = NULL;
    if (spi_bus_add_device(map_host(host), &dcfg, &dev) != ESP_OK) {
        return USOS_PAL_ERR_COMM;
    }

    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    t.length = len * 8U;
    t.tx_buffer = tx;
    t.rx_buffer = rx;

    esp_err_t err = spi_device_transmit(dev, &t);
    (void)spi_bus_remove_device(dev);
    return (err == ESP_OK) ? USOS_PAL_OK : USOS_PAL_ERR_COMM;
}

int usos_pal_spi_recover_bus(uint8_t host)
{
    if (host >= USOS_PAL_SPI_HOSTS) {
        return USOS_PAL_ERR_INVALID;
    }
    if (!s_spi_init[host]) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }
    (void)spi_bus_free(map_host(host));
    s_spi_init[host] = false;
    return USOS_PAL_OK;
}
