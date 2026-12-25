#include "usos_pal_platform.h"
#include "usos_pal_hw.h"
#include <stddef.h>

const char *usos_pal_platform_family_str(usos_platform_family_t fam)
{
    switch (fam) {
        case USOS_PLATFORM_ESP32:     return "ESP32";
        case USOS_PLATFORM_HOST_MOCK: return "HOST_MOCK";
        default:                      return "UNKNOWN";
    }
}

const char *usos_pal_platform_mcu_str(usos_mcu_type_t mcu)
{
    switch (mcu) {
        case USOS_MCU_ESP32:    return "ESP32";
        case USOS_MCU_ESP32_S2: return "ESP32-S2";
        case USOS_MCU_ESP32_S3: return "ESP32-S3";
        case USOS_MCU_ESP32_C3: return "ESP32-C3";
        case USOS_MCU_ESP32_C6: return "ESP32-C6";
        case USOS_MCU_HOST:     return "HOST_SIM";
        default:                return "UNKNOWN";
    }
}

const char *usos_pal_platform_board_str(usos_board_id_t board)
{
    switch (board) {
        case USOS_BOARD_ID_GENERIC:         return "GENERIC";
        case USOS_BOARD_ID_ESP32_DEVKIT_V1: return "ESP32_DEVKIT_V1";
        case USOS_BOARD_ID_ESP32_S3_DEVKITC:return "ESP32_S3_DEVKITC";
        case USOS_BOARD_ID_ESP32_C3_DEVKITM:return "ESP32_C3_DEVKITM";
        case USOS_BOARD_ID_HOST_SIM:        return "HOST_SIM";
        default:                            return "UNKNOWN";
    }
}

bool usos_pal_platform_has_cap(usos_hw_cap_t cap)
{
    usos_platform_info_t info;
    if (usos_pal_platform_get_info(&info) != 0) {
        return false;
    }
    return ((info.capabilities & (uint32_t)cap) == (uint32_t)cap);
}

int usos_pal_platform_check_cap(uint32_t required_caps)
{
    usos_platform_info_t info;
    if (usos_pal_platform_get_info(&info) != 0) {
        return USOS_PAL_ERR_INVALID;
    }
    if ((info.capabilities & required_caps) != required_caps) {
        return USOS_PAL_ERR_UNSUPPORTED;
    }
    return USOS_PAL_OK;
}

static bool valid_gpio_for_mcu(usos_mcu_type_t mcu, uint16_t pin)
{
    switch (mcu) {
        case USOS_MCU_ESP32:
            if (pin > 39U || (pin >= 6U && pin <= 11U)) {
                return false;
            }
            return true;
        case USOS_MCU_ESP32_S2:
            return (pin <= 46U);
        case USOS_MCU_ESP32_S3:
            return (pin <= 48U);
        case USOS_MCU_ESP32_C3:
            return (pin <= 21U);
        case USOS_MCU_ESP32_C6:
            return (pin <= 30U);
        case USOS_MCU_HOST:
            return (pin <= 48U);
        default:
            return false;
    }
}

int usos_pal_platform_validate_pin(usos_bus_type_t bus, uint8_t port, uint16_t pin)
{
    usos_platform_info_t info;
    if (usos_pal_platform_get_info(&info) != 0) {
        return USOS_PAL_ERR_INVALID;
    }

    switch (bus) {
        case USOS_BUS_GPIO:
            if ((info.capabilities & (uint32_t)USOS_HW_CAP_GPIO) == 0U) {
                return USOS_PAL_ERR_UNSUPPORTED;
            }
            return valid_gpio_for_mcu(info.mcu, pin) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;

        case USOS_BUS_1WIRE:
            if ((info.capabilities & (uint32_t)USOS_HW_CAP_1WIRE) == 0U) {
                return USOS_PAL_ERR_UNSUPPORTED;
            }
            return valid_gpio_for_mcu(info.mcu, pin) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;

        case USOS_BUS_ADC:
            if ((info.capabilities & (uint32_t)USOS_HW_CAP_ADC) == 0U) {
                return USOS_PAL_ERR_UNSUPPORTED;
            }
            if (info.mcu == USOS_MCU_ESP32) {
                /* Classic ESP32 ADC1: GPIOs 32..39; ADC2 conflicts with Wi-Fi */
                if (pin >= 32U && pin <= 39U) {
                    return USOS_PAL_OK;
                }
                if ((info.capabilities & (uint32_t)USOS_HW_CAP_WIFI) != 0U) {
                    return USOS_PAL_ERR_UNSUPPORTED;
                }
            }
            return valid_gpio_for_mcu(info.mcu, pin) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;

        case USOS_BUS_I2C:
            if ((info.capabilities & (uint32_t)USOS_HW_CAP_I2C) == 0U) {
                return USOS_PAL_ERR_UNSUPPORTED;
            }
            if (info.mcu == USOS_MCU_ESP32_C3 && port > 0U) {
                return USOS_PAL_ERR_INVALID;
            }
            return (port <= 1U && pin <= 0x7FU) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;

        case USOS_BUS_SPI:
            if ((info.capabilities & (uint32_t)USOS_HW_CAP_SPI) == 0U) {
                return USOS_PAL_ERR_UNSUPPORTED;
            }
            return (port <= 2U) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;

        case USOS_BUS_UART:
            if ((info.capabilities & (uint32_t)USOS_HW_CAP_UART) == 0U) {
                return USOS_PAL_ERR_UNSUPPORTED;
            }
            if (info.mcu == USOS_MCU_ESP32_C3 && port > 1U) {
                return USOS_PAL_ERR_INVALID;
            }
            return (port <= 2U) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;

        default:
            return USOS_PAL_ERR_UNSUPPORTED;
    }
}
