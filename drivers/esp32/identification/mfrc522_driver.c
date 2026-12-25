#include "mfrc522_driver.h"
#include "sensor_driver_types.h"
#include "usos_pal_hw.h"
#include "usos_pal_rtos.h"
#include <stddef.h>

#define MFRC522_REG_COMMAND    0x01U
#define MFRC522_REG_COM_IRQ    0x04U
#define MFRC522_REG_FIFO_DATA  0x09U
#define MFRC522_REG_FIFO_LEVEL 0x0AU
#define MFRC522_REG_BIT_FRAMING 0x0DU
#define MFRC522_REG_TX_CONTROL 0x14U
#define MFRC522_REG_TX_ASK     0x15U
#define MFRC522_REG_VERSION    0x37U

#define MFRC522_CMD_IDLE       0x00U
#define MFRC522_CMD_TRANSCEIVE 0x0CU
#define MFRC522_CMD_SOFT_RESET 0x0FU

static int reg_write(const mfrc522_dev_t *dev, uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = { (uint8_t)((reg << 1) & 0x7EU), val };
    uint8_t rx[2] = {0};
    return (usos_pal_spi_transfer(dev->cfg.spi_host, dev->cfg.cs_pin, tx, rx, 2U) == USOS_PAL_OK)
               ? SENSOR_DRV_OK
               : SENSOR_DRV_ERR_COMM;
}

static int reg_read(const mfrc522_dev_t *dev, uint8_t reg, uint8_t *out_val)
{
    uint8_t tx[2] = { (uint8_t)(((reg << 1) & 0x7EU) | 0x80U), 0x00U };
    uint8_t rx[2] = {0};
    if (usos_pal_spi_transfer(dev->cfg.spi_host, dev->cfg.cs_pin, tx, rx, 2U) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    *out_val = rx[1];
    return SENSOR_DRV_OK;
}

int mfrc522_driver_hw_reset(mfrc522_dev_t *dev)
{
    if (dev == NULL || dev->cfg.rst_pin == 0xFFFFU) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }
    return (usos_pal_gpio_reset(dev->cfg.rst_pin, 10U) == USOS_PAL_OK)
               ? SENSOR_DRV_OK
               : SENSOR_DRV_ERR_COMM;
}

int mfrc522_driver_init(mfrc522_dev_t *dev, const mfrc522_config_t *cfg)
{
    if (dev == NULL || cfg == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    dev->cfg = *cfg;

    if (dev->cfg.rst_pin != 0xFFFFU) {
        if (usos_pal_gpio_config(dev->cfg.rst_pin, USOS_GPIO_MODE_OUTPUT, false, false) == USOS_PAL_OK) {
            (void)usos_pal_gpio_reset(dev->cfg.rst_pin, 10U);
        }
    }

    if (usos_pal_spi_init(dev->cfg.spi_host, dev->cfg.mosi_pin,
                          dev->cfg.miso_pin, dev->cfg.sclk_pin) != USOS_PAL_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }

    (void)reg_write(dev, MFRC522_REG_COMMAND, MFRC522_CMD_SOFT_RESET);
    usos_pal_delay_ms(5U);

    uint8_t ver = 0U;
    if (reg_read(dev, MFRC522_REG_VERSION, &ver) != SENSOR_DRV_OK) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }
    dev->chip_version = ver;
    if (ver != 0x91U && ver != 0x92U && ver != 0x88U) {
        dev->initialized = false;
        return SENSOR_DRV_ERR_COMM;
    }

    (void)reg_write(dev, MFRC522_REG_TX_ASK, 0x40U);
    uint8_t txc = 0U;
    if (reg_read(dev, MFRC522_REG_TX_CONTROL, &txc) == SENSOR_DRV_OK && (txc & 0x03U) != 0x03U) {
        (void)reg_write(dev, MFRC522_REG_TX_CONTROL, (uint8_t)(txc | 0x03U));
    }

    dev->initialized = true;
    return SENSOR_DRV_OK;
}

int mfrc522_driver_reinit(mfrc522_dev_t *dev)
{
    if (dev == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    (void)usos_pal_bus_recover(USOS_BUS_SPI, dev->cfg.spi_host);
    dev->initialized = false;
    return mfrc522_driver_init(dev, &dev->cfg);
}

int mfrc522_driver_read(mfrc522_dev_t *dev, bool *out_card_present, int32_t *out_uid32)
{
    if (dev == NULL || out_card_present == NULL || out_uid32 == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    if (!dev->initialized) {
        int irc = mfrc522_driver_init(dev, &dev->cfg);
        if (irc != SENSOR_DRV_OK) {
            return irc;
        }
    }

    /* Send REQA (0x26) with 7-bit framing */
    (void)reg_write(dev, MFRC522_REG_COMMAND, MFRC522_CMD_IDLE);
    (void)reg_write(dev, MFRC522_REG_COM_IRQ, 0x7FU);
    (void)reg_write(dev, MFRC522_REG_FIFO_LEVEL, 0x80U);
    (void)reg_write(dev, MFRC522_REG_FIFO_DATA, 0x26U);
    (void)reg_write(dev, MFRC522_REG_BIT_FRAMING, 0x87U);
    (void)reg_write(dev, MFRC522_REG_COMMAND, MFRC522_CMD_TRANSCEIVE);
    usos_pal_delay_ms(5U);

    uint8_t irq = 0U, fifo_lvl = 0U;
    if (reg_read(dev, MFRC522_REG_COM_IRQ, &irq) != SENSOR_DRV_OK ||
        reg_read(dev, MFRC522_REG_FIFO_LEVEL, &fifo_lvl) != USOS_PAL_OK) {
        return SENSOR_DRV_ERR_COMM;
    }
    if ((irq & 0x20U) == 0U || fifo_lvl < 2U) {
        *out_card_present = false;
        *out_uid32 = 0;
        return SENSOR_DRV_OK;
    }

    /* Anticollision CL1 (0x93, 0x20) */
    (void)reg_write(dev, MFRC522_REG_COMMAND, MFRC522_CMD_IDLE);
    (void)reg_write(dev, MFRC522_REG_COM_IRQ, 0x7FU);
    (void)reg_write(dev, MFRC522_REG_FIFO_LEVEL, 0x80U);
    (void)reg_write(dev, MFRC522_REG_FIFO_DATA, 0x93U);
    (void)reg_write(dev, MFRC522_REG_FIFO_DATA, 0x20U);
    (void)reg_write(dev, MFRC522_REG_BIT_FRAMING, 0x80U);
    (void)reg_write(dev, MFRC522_REG_COMMAND, MFRC522_CMD_TRANSCEIVE);
    usos_pal_delay_ms(5U);

    if (reg_read(dev, MFRC522_REG_FIFO_LEVEL, &fifo_lvl) != SENSOR_DRV_OK || fifo_lvl < 4U) {
        *out_card_present = false;
        *out_uid32 = 0;
        return SENSOR_DRV_OK;
    }

    uint8_t uid[4] = {0};
    for (int i = 0; i < 4; ++i) {
        (void)reg_read(dev, MFRC522_REG_FIFO_DATA, &uid[i]);
    }
    *out_card_present = true;
    *out_uid32 = (int32_t)(((uint32_t)uid[0] << 24) | ((uint32_t)uid[1] << 16) |
                           ((uint32_t)uid[2] << 8) | uid[3]);
    return SENSOR_DRV_OK;
}
