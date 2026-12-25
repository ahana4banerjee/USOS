#ifndef USOS_PAL_PLATFORM_H
#define USOS_PAL_PLATFORM_H

#include "usos_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    USOS_PLATFORM_UNKNOWN = 0,
    USOS_PLATFORM_ESP32,
    USOS_PLATFORM_HOST_MOCK
} usos_platform_family_t;

typedef enum {
    USOS_MCU_UNKNOWN = 0,
    USOS_MCU_ESP32,
    USOS_MCU_ESP32_S2,
    USOS_MCU_ESP32_S3,
    USOS_MCU_ESP32_C3,
    USOS_MCU_ESP32_C6,
    USOS_MCU_HOST
} usos_mcu_type_t;

typedef enum {
    USOS_BOARD_ID_UNKNOWN = 0,
    USOS_BOARD_ID_GENERIC,
    USOS_BOARD_ID_ESP32_DEVKIT_V1,
    USOS_BOARD_ID_ESP32_S3_DEVKITC,
    USOS_BOARD_ID_ESP32_C3_DEVKITM,
    USOS_BOARD_ID_HOST_SIM
} usos_board_id_t;

typedef enum {
    USOS_HW_CAP_NONE          = 0U,
    USOS_HW_CAP_GPIO          = (1U << 0),
    USOS_HW_CAP_ADC           = (1U << 1),
    USOS_HW_CAP_DAC           = (1U << 2),
    USOS_HW_CAP_I2C           = (1U << 3),
    USOS_HW_CAP_SPI           = (1U << 4),
    USOS_HW_CAP_UART          = (1U << 5),
    USOS_HW_CAP_1WIRE         = (1U << 6),
    USOS_HW_CAP_PWM           = (1U << 7),
    USOS_HW_CAP_TIMER         = (1U << 8),
    USOS_HW_CAP_WDT           = (1U << 9),
    USOS_HW_CAP_HW_RESET      = (1U << 10),
    USOS_HW_CAP_WIFI          = (1U << 11),
    USOS_HW_CAP_BLE           = (1U << 12),
    USOS_HW_CAP_RUNTIME_STATS = (1U << 13),
    USOS_HW_CAP_HEAP_INFO     = (1U << 14)
} usos_hw_cap_t;

typedef struct {
    usos_platform_family_t platform_family;
    usos_mcu_type_t mcu;
    usos_board_id_t board;
    uint16_t chip_revision;
    uint8_t cpu_cores;
    uint32_t cpu_freq_mhz;
    uint32_t flash_size_mb;
    uint32_t capabilities;
    bool board_validated;
    bool runtime_id_ok;
} usos_platform_info_t;

/**
 * @brief Populate platform identity, MCU model, board identity, and capabilities.
 * @return 0 on success, negative on error.
 */
int usos_pal_platform_get_info(usos_platform_info_t *out_info);

/**
 * @brief Check whether a specific hardware capability is supported on this platform.
 */
bool usos_pal_platform_has_cap(usos_hw_cap_t cap);

/**
 * @brief Validate a bitmask of required capabilities (returns 0 if all supported, -2 if unsupported).
 */
int usos_pal_platform_check_cap(uint32_t required_caps);

/**
 * @brief Validate whether a pin/port combination is valid for the given bus on the active MCU/board.
 * @return 0 if valid, negative on invalid pin/port or unsupported bus.
 */
int usos_pal_platform_validate_pin(usos_bus_type_t bus, uint8_t port, uint16_t pin);

const char *usos_pal_platform_family_str(usos_platform_family_t fam);
const char *usos_pal_platform_mcu_str(usos_mcu_type_t mcu);
const char *usos_pal_platform_board_str(usos_board_id_t board);

#ifdef __cplusplus
}
#endif

#endif /* USOS_PAL_PLATFORM_H */
