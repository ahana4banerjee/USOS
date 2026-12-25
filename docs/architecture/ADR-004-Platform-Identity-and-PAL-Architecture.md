# ADR-004: Platform Identity and Platform Abstraction Architecture

**Status:** Proposed / Approved for Stage 10 Implementation  
**Date:** 2026-12-25  
**Related Requirements:** `SW-001`–`SW-005`, `PLT-001`–`PLT-005`, `FR-004`, `TEL-002`

---

## 1. Context & Problem Statement

During the Stage 10 audit of the existing codebase:
1. `src/observation/`, `src/reliability/`, `src/recovery/`, and `src/adaptive/` already compile cleanly without ESP-IDF or FreeRTOS headers.
2. However, **`src/telemetry/`** directly `#include`s `freertos/FreeRTOS.h`, `freertos/task.h`, `freertos/semphr.h`, `esp_wifi.h`, `esp_netif.h`, `nvs_flash.h`, and `mqtt_client.h`.
3. `platform/esp32_freertos/usos_pal_esp32.c` leaves `usos_pal_bus_recover()` and `usos_pal_wdt_status()` as no-op stubs.
4. USOS has no `usos_platform_info_t` structure, no explicit development-board configuration, and no capability validation (e.g., checking valid ADC1 pins or I2C/SPI/1-Wire availability across ESP32 variants).

---

## 2. Considered Alternatives

1. **Keep `#ifdef ESP_PLATFORM` inside `src/telemetry/` and hardcode ESP32 GPIO assumptions:** Rejected because it leaks RTOS/ESP-IDF dependencies into `src/` and breaks portability to other MCUs/boards.
2. **Place MQTT/Wi-Fi functions inside `usos_pal_hw.h`:** Rejected because network/MQTT transport is unrelated to low-level hardware bus/GPIO recovery.
3. **Logically partitioned PAL (`platform`, `rtos`, `hw`, `telemetry_transport`) with `platform/common/`, `platform/esp32/`, and `platform/mock/`:** **SELECTED.**

---

## 3. Selected Architecture

### 3.1 Platform Identity & Capability Model (`include/usos_pal_platform.h`)
- **Structure (`usos_platform_info_t`):**
  - `platform_family` (e.g., `USOS_PLATFORM_ESP32`, `USOS_PLATFORM_HOST_MOCK`)
  - `mcu` (e.g., `USOS_MCU_ESP32`, `USOS_MCU_ESP32_S3`, `USOS_MCU_ESP32_C3`)
  - `board` (e.g., `USOS_BOARD_ESP32_DEVKIT_V1`, `USOS_BOARD_ESP32_S3_DEVKITC`, `USOS_BOARD_GENERIC`)
  - `rtos` (`USOS_RTOS_FREERTOS`, `USOS_RTOS_NONE`)
  - `framework` (`USOS_FW_ESP_IDF`, `USOS_FW_HOST_CMAKE`)
  - `chip_revision` (runtime), `cpu_cores` (runtime), `capabilities` bitmask (`GPIO`, `ADC`, `I2C`, `SPI`, `UART`, `1WIRE`, `TIMER`, `WIFI`, `RUNTIME_STATS`, `HEAP_INFO`).
- **Compile-Time vs. Runtime Discovery:**
  - Because ESP32 silicon cannot identify commercial development-board PCB layouts at runtime, **board identity is explicitly selected via Kconfig (`CONFIG_USOS_BOARD_*`)**, which defines valid GPIOs, ADC1 channels (avoiding ADC2 contention when Wi-Fi is active), and bus counts.
  - Runtime discovery (`esp_chip_info()`, `esp_get_free_heap_size()`) populates MCU model, core count, revision, and memory metrics.

### 3.2 Separated PAL Interfaces
| Header | Responsibility |
|---|---|
| `usos_pal_platform.h` | Platform/MCU/board identity, capability flags, pin/bus validation helpers |
| `usos_pal_rtos.h` | Static tasks (`usos_task`, `usos_tel_task`), queues, static mutexes (`usos_pal_mutex_*`), timing (`tick_ms`/`tick_us`, `delay_ms`), memory (`heap_free`/`heap_min`), runtime stats |
| `usos_pal_hw.h` | Bus/peripheral operations (GPIO, I2C, SPI, ADC, 1-Wire), real `usos_pal_bus_recover()` (I2C SCL pulse recovery), `usos_pal_gpio_reset()`, `usos_pal_wdt_status()`, `usos_pal_task_restart_safe()` |
| `usos_pal_telemetry.h` | Asynchronous Wi-Fi/MQTT transport boundary (`usos_pal_tel_transport_start`, `publish`, `is_connected`, `reconnect_count`, `static_ram`) |

### 3.3 Backend Organisation & Build Integration
```text
platform/
├── common/    # Shared platform validation & capability helpers
├── esp32/     # ESP32 + ESP-IDF + FreeRTOS PAL + Wi-Fi/MQTT transport backend
└── mock/      # Host unit-test PAL & mock telemetry transport
```
- Core modules in `src/` (including `src/telemetry/`) **never** include `freertos/*` or `esp_*` headers directly.
- **Complete Platform Driver Ownership:** All ESP32 peripheral drivers (GPIO, ADC, I2C, SPI, UART, 1-Wire), timing/memory, RTOS, reset/WDT, and Wi-Fi/MQTT transport implementations reside inside USOS (`platform/esp32/` and `drivers/esp32/`). Applications only select the target board via Kconfig (`CONFIG_USOS_BOARD_*`) and never implement or copy platform glue.
- Root `CMakeLists.txt` selects `platform/esp32/` for ESP-IDF builds and `platform/mock/` for host builds, failing with a clear `FATAL_ERROR` for unsupported platform targets.
- Existing `--wrap=app_main` startup and `usos_register_adapter()` CMake codegen remain preserved.

---

## 4. Consequences & Trade-Offs
- **Positive:** Complete isolation of ESP-IDF/FreeRTOS in `platform/esp32/`; core + telemetry compile identically on host and ESP32; board-level pin/capability checks catch invalid sensor wiring early.
- **Trade-off:** Requires migrating `platform/esp32_freertos/` to `platform/esp32/` and routing `usos_telemetry` mutex/task/MQTT calls through PAL wrappers in Stage 10.
