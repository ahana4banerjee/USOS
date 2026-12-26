#include "usos_pal_platform.h"
#include "usos_pal_hw.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_private/esp_clk.h"
#include "sdkconfig.h"
#include <stddef.h>

static usos_mcu_type_t map_chip_model(esp_chip_model_t model)
{
    switch (model) {
        case CHIP_ESP32:   return USOS_MCU_ESP32;
        case CHIP_ESP32S2: return USOS_MCU_ESP32_S2;
        case CHIP_ESP32S3: return USOS_MCU_ESP32_S3;
        case CHIP_ESP32C3: return USOS_MCU_ESP32_C3;
        case CHIP_ESP32C6: return USOS_MCU_ESP32_C6;
        default:           return USOS_MCU_UNKNOWN;
    }
}

static usos_board_id_t configured_board(void)
{
#if defined(CONFIG_USOS_BOARD_ESP32_DEVKIT_V1)
    return USOS_BOARD_ID_ESP32_DEVKIT_V1;
#elif defined(CONFIG_USOS_BOARD_ESP32_S3_DEVKITC)
    return USOS_BOARD_ID_ESP32_S3_DEVKITC;
#elif defined(CONFIG_USOS_BOARD_ESP32_C3_DEVKITM)
    return USOS_BOARD_ID_ESP32_C3_DEVKITM;
#elif defined(CONFIG_USOS_BOARD_GENERIC)
    return USOS_BOARD_ID_GENERIC;
#else
    return USOS_BOARD_ID_UNKNOWN;
#endif
}

static bool validate_board_against_mcu(usos_board_id_t board, usos_mcu_type_t mcu)
{
    switch (board) {
        case USOS_BOARD_ID_ESP32_DEVKIT_V1:  return (mcu == USOS_MCU_ESP32);
        case USOS_BOARD_ID_ESP32_S3_DEVKITC: return (mcu == USOS_MCU_ESP32_S3);
        case USOS_BOARD_ID_ESP32_C3_DEVKITM: return (mcu == USOS_MCU_ESP32_C3);
        case USOS_BOARD_ID_GENERIC:          return (mcu != USOS_MCU_UNKNOWN);
        case USOS_BOARD_ID_UNKNOWN:
        default:                             return false;
    }
}

int usos_pal_platform_get_info(usos_platform_info_t *out_info)
{
    if (out_info == NULL) {
        return USOS_PAL_ERR_INVALID;
    }

    static bool s_cached = false;
    static usos_platform_info_t s_info;
    if (s_cached) {
        *out_info = s_info;
        return USOS_PAL_OK;
    }

    esp_chip_info_t chip;
    esp_chip_info(&chip);

    out_info->platform_family = USOS_PLATFORM_ESP32;
    out_info->mcu = map_chip_model(chip.model);
    out_info->board = configured_board();
    out_info->chip_revision = chip.revision;
    out_info->cpu_cores = chip.cores;
    out_info->cpu_freq_mhz = (uint32_t)(esp_clk_cpu_freq() / 1000000);
    out_info->runtime_id_ok = (out_info->mcu != USOS_MCU_UNKNOWN);
    out_info->board_validated = validate_board_against_mcu(out_info->board, out_info->mcu);

    uint32_t flash_bytes = 0U;
    if (esp_flash_get_size(NULL, &flash_bytes) == ESP_OK) {
        out_info->flash_size_mb = flash_bytes / (1024U * 1024U);
    } else {
        out_info->flash_size_mb = 0U;
    }

    uint32_t caps = (uint32_t)(USOS_HW_CAP_GPIO | USOS_HW_CAP_ADC |
                               USOS_HW_CAP_I2C | USOS_HW_CAP_SPI |
                               USOS_HW_CAP_UART | USOS_HW_CAP_1WIRE |
                               USOS_HW_CAP_PWM | USOS_HW_CAP_TIMER |
                               USOS_HW_CAP_WDT | USOS_HW_CAP_HW_RESET |
                               USOS_HW_CAP_HEAP_INFO);

    if (out_info->mcu == USOS_MCU_ESP32 || out_info->mcu == USOS_MCU_ESP32_S2) {
        caps |= (uint32_t)USOS_HW_CAP_DAC;
    }
    if ((chip.features & CHIP_FEATURE_WIFI_BGN) != 0U) {
        caps |= (uint32_t)USOS_HW_CAP_WIFI;
    }
    if ((chip.features & CHIP_FEATURE_BLE) != 0U) {
        caps |= (uint32_t)USOS_HW_CAP_BLE;
    }
#if configUSE_TRACE_FACILITY && configGENERATE_RUN_TIME_STATS
    caps |= (uint32_t)USOS_HW_CAP_RUNTIME_STATS;
#endif

    out_info->capabilities = caps;
    s_info = *out_info;
    s_cached = true;
    return USOS_PAL_OK;
}
