#ifndef MFRC522_DRIVER_H
#define MFRC522_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t spi_host;
    uint16_t mosi_pin;
    uint16_t miso_pin;
    uint16_t sclk_pin;
    uint16_t cs_pin;
    uint16_t rst_pin; /**< 0xFFFF if no hardware reset pin wired */
} mfrc522_config_t;

typedef struct {
    mfrc522_config_t cfg;
    uint8_t chip_version;
    bool initialized;
} mfrc522_dev_t;

int mfrc522_driver_init(mfrc522_dev_t *dev, const mfrc522_config_t *cfg);
int mfrc522_driver_reinit(mfrc522_dev_t *dev);
int mfrc522_driver_hw_reset(mfrc522_dev_t *dev);
int mfrc522_driver_read(mfrc522_dev_t *dev, bool *out_card_present, int32_t *out_uid32);

#ifdef __cplusplus
}
#endif

#endif /* MFRC522_DRIVER_H */
