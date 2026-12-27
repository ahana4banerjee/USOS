# USOS v1.0.0 Release Notes (Phase 1 Freeze)

**Release Version:** `v1.0.0`  
**Release Date:** 2026-12-27  
**Target Platform:** ESP32 (`ESP-IDF >= 5.5.0`, tested on `v5.5.6`, FreeRTOS)

---

## Included Functionality

- **Declarative Zero-Code Integration:** `#include "usos.h"`, `USOS_ADAPTER(...)`, and CMake `usos_register_adapter(TARGET ${COMPONENT_LIB})` with automatic `--wrap=app_main` startup and Tier-1 `--wrap` / Tier-2 instance dispatch.
- **USOS-Owned Driver Library (`15/15` Bundled Drivers):**
  - **Wokwi-Verified (`12`):** `DHT22`, `BMP180`, `NTC Thermistor`, `HC-SR04`, `PIR HC-SR501`, `LDR`, `MPU6050`, `MQ-2`, `MFRC522`, `Potentiometer`, `Analog Joystick`, `Pushbutton`.
  - **ESP-IDF Built (Pending Physical HW / Deferred):** `BMP280` (no native Wokwi part), `DS18B20`, `HX711`.
- **ESP32 Platform Abstraction Layer (PAL):** Shared `I2C0`, `ADC1`, `SPI2`, `GPIO`, `1-Wire`, `UART`, `FreeRTOS`, `WDT`, and `Platform Identity` (`usos_pal_*`).
- **Core Reliability Engines:** Continuous multi-channel observation (`USOS_MAX_SENSORS = 16`, `USOS_MAX_CHANNELS = 8`), 6-factor health scoring (`0–100`), fault detection (`COMM_FAILURE`, `TIMEOUT`, `OUT_OF_RANGE`, `STUCK_VALUE`, `MISSED_SAMPLES`, `BUS_NACK`, `HEAP_PRESSURE`), bounded self-healing (`RETRY → REINIT_DRIVER → RESET_HW → ISOLATED`), and adaptive sampling (`NORMAL`, `STABLE`, `HIGH_ACTIVITY`, `DIAGNOSTIC`, `RESOURCE_CONSTRAINED`).
- **Optional MQTT Telemetry:** Non-blocking priority queue (`CONFIG_USOS_ENABLE_TELEMETRY=y/n`); local reliability operates 100% autonomously offline.

## Build Requirements

- **ESP-IDF:** `v5.5.0` or newer (verified with `v5.5.6`).
- **Target:** `esp32` (ESP32 DevKit / WROOM / WROVER).

## Known Limitations

- **Physical Hardware:** All runtime validations to date were performed in **Wokwi** virtual ESP32 simulations; physical ESP32 hardware bench validation is scheduled for Phase 4-2.
- **Platform Scope:** Only `esp32` (ESP-IDF + FreeRTOS) is supported in `v1.0.0`. Arduino, STM32, and Raspberry Pi Pico are not supported in this release.
- **Tier-1 `--wrap` Scope:** Linker wrapping applies to non-inlined C functions in separate translation units; multi-instance drivers use Tier-2 explicit `USOS_SENSOR_*` dispatch.

## Validation Results

- **Host Unit Tests:** `11/11` CTest suites (`stage2_unit_tests` – `stage13_unit_tests`) passed under `-std=c11 -Wall -Wextra -Werror`.
- **Platform Isolation:** `0` forbidden ESP-IDF/FreeRTOS includes in `src/` and `include/`.
- **External ZIP Validation:** Independently extracted `USOS-v1.0.0.zip` into an external ESP-IDF project (`USOS_External_Validation/components/USOS/`) and built cleanly on ESP-IDF `v5.5.6`.
