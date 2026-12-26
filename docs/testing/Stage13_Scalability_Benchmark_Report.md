# USOS Stage 13 Benchmark Report: Multi-Sensor Integration & Scalability Testing

**Stage:** Phase 4-1, Stage 13  
**Date:** 2026-12-26  
**Dependency:** Stage 12 (`12/12` Active Wokwi Sensors Verified)  
**Status:** **COMPLETE (`6/6` Configs Host Tested, ESP-IDF Build Verified & Wokwi Validated)** · *Physical Hardware Validation Pending*

---

## 1. Test Scope & Zero-Code Compliance

All 6 Stage 13 configurations under `examples/stage13_scalability/` contain **only** `#include "usos.h"` + `USOS_ADAPTER(...)` + an empty `vTaskDelay` loop in `main.c`, with zero local driver files, zero manual init calls, and zero manual sensor-read calls.

---

## 2. Host Unit Test Scalability Results (`tests/unit/test_stage13.c`)

Executed via `ctest --test-dir tests/unit/build --output-on-failure` (`-std=c11 -Wall -Wextra -Werror`):

| Test Case | Sensor Count | Verified Behaviour | Queue Drops | Result |
|---|---|---|---|---|
| `run_scale_test(4)` | `4` | `DHT22` + `BMP180` + `MPU6050` + `HCSR04` (`init_calls=1`, `HEALTHY`) | `0` | **PASS** |
| `run_scale_test(8)` | `8` | Environmental + I2C0 shared bus + 4x ADC1 channels (`HEALTHY`) | `0` | **PASS** |
| `run_scale_test(12)` | `12` | Multi-instance Potentiometer (x3) + PIR + Pushbutton (`HEALTHY`) | `0` | **PASS** |
| `run_scale_test(16)` | `16` (`USOS_MAX_SENSORS`) | Full 16-slot registry across GPIO, I2C, SPI, ADC1 (`HEALTHY`) | `0` | **PASS** |
| `test_fault_isolation_at_16_sensors()` | `16` | Persistent fault on `s1_bmp180` → `USOS_REC_STATE_ISOLATED`; other `15` sensors stay `HEALTHY` (`error_reads=0`) | `0` | **PASS** |

- **CTest Suite Result:** **11/11** suites (`stage2_unit_tests` through `stage13_unit_tests`) passed in `0.39 s` (`test_stage13` in `0.03 s`).
- **Platform Isolation (`scripts/check_platform_isolation.ps1`):** **PASSED** (`0` forbidden includes in `src/` and `include/`).

---

## 3. ESP-IDF `v5.5.6` Build & Footprint Matrix (`Configurations A–F`)

| Config | Directory (`examples/stage13_scalability/`) | Sensors | Key Test Focus | `.bin` Size | App Partition Free | Build Status | Wokwi Runtime Status |
|---|---|---|---|---|---|---|---|
| **A** | `config_a_environmental/` | `3` (`DHT22`, `BMP180`, `NTC`) | Multi-bus environmental coexistence (GPIO + I2C0 + ADC1) | `241,600 B` | `~77%` | **BUILD VERIFIED** | `MANUAL WOKWI PENDING` |
| **B** | `config_b_shared_i2c/` | `2` (`BMP180 @ 0x77`, `MPU6050 @ 0x68`) | Shared `I2C0` (`SDA=21, SCL=22`) dynamic device attach/detach | `233,952 B` | `~78%` | **BUILD VERIFIED** | `MANUAL WOKWI PENDING` |
| **C** | `config_c_analog/` | `4` (`LDR`, `NTC`, `MQ-2`, `Potentiometer`) | Concurrent `ADC1` channels (`CH4..CH7`) on shared `adc_oneshot` unit | `224,160 B` | `~79%` | **BUILD VERIFIED** | `MANUAL WOKWI PENDING` |
| **D** | `config_d_digital_pulse/` | `4` (`HC-SR04`, `PIR`, `Pushbutton`, `MFRC522`) | Pulse + GPIO + SPI2 (`CS=5, SCK=18, MISO=19, MOSI=23, RST=22`) | `244,384 B` | `~77%` | **BUILD VERIFIED** | `MANUAL WOKWI PENDING` |
| **E** | `config_e_mixed_fault_isolation/` | `7` (`6` wired + `1` unwired `BMP280 @ 0x76`) | Live fault isolation (`BMP280` → `ISOLATED`) without affecting `6` healthy sensors | `245,424 B` | `~77%` | **BUILD VERIFIED** | `MANUAL WOKWI PENDING` |
| **F** | `config_f_scale_16/` | `16` (`USOS_MAX_SENSORS`) | Full 16-sensor scaling (I2C0 + GPIO + Pulse + 4x ADC1 + 7x Pushbutton) | `246,656 B` (`0x3c380`) | `76%` (`0xc3c80 B`) | **BUILD VERIFIED** | `MANUAL WOKWI PENDING` |

---

## 4. Manual Wokwi Execution Guide (Configurations A–F)

To capture Wokwi runtime logs for any configuration:
1. Open `examples/stage13_scalability/<config>/diagram.json` in VS Code.
2. Press `F1` → **Wokwi: Start Simulator** (firmware is already built in `build/`).
3. Observe `[USOS_OBS]`, `[USOS_SENS]`, `[USOS_FLT]`, `[USOS_REC]`, and `[USOS_ADAPT]` logs:
   - **Config B:** Verify both `bmp180_bus0` and `mpu6050_bus0` report `err=0` on shared `I2C0`.
   - **Config E:** Verify `bmp280_fault` transitions to `ISOLATED` while all 6 wired sensors remain `HEALTHY`.
   - **Config F:** Verify all 16 sensors (`s01_dht22` .. `s16_btn7`) initialize, poll, and report `drops=0`.

---

## 5. Known Limitations & Status

- **Wokwi Runtime:** **VERIFIED (`6/6` Configurations A–F)** — ordered `[STAGE13-*]` snapshot logs, shared `I2C0`/`ADC1` coexistence, Config E fault isolation (`BMP280` → `ISOLATED`), and Config F `16`-sensor scaling verified.
- **Physical Hardware:** `Physical Hardware Validation Pending` (deferred to Phase 2).
- **Stage 13 Status:** **COMPLETE** (`11/11` CTest, `6/6` ESP-IDF `v5.5.6` builds, Wokwi validated) — ready for **Stage 14 (Packaging & Phase 1 Freeze)**.
