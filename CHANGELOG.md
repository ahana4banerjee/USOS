# USOS Project Journal & Changelog

> **Purpose:** This is a stage-by-stage learning journal for the **USOS (Universal Sensor Operating System)** B.Tech 4th Year Major Project (ECE). It records **what** was built, **why** key engineering choices were made, **how** things work under the hood, and **what** lessons were learned—to support project understanding, report writing, and viva/presentation preparation.
>
> *Updated at the completion of every stage with dates.*

---

## [Phase 4-1 — v1.0.0 ZIP Distribution & External Validation] — 2026-12-27

### What We Built
- **Clean Release Package (`dist/USOS-v1.0.0/` & `dist/USOS-v1.0.0.zip`):** Packaged `CMakeLists.txt`, `idf_component.yml`, `Kconfig`, `LICENSE`, `README.md`, `RELEASE_NOTES.md`, `cmake/`, `drivers/`, `include/`, `platform/`, `src/`, and `docs/{USOS_Installation_and_Integration_Guide.md,Supported_Platforms.md}` (`121,250 B` ZIP).
- **Independent External Consumer Validation (`D:\Projects\College\USOS_External_Validation\`):** Extracted `USOS-v1.0.0.zip` directly into `components/USOS/` outside the USOS repository and built `usos_external_validation.bin` (`0x3aef0` B, `77%` partition free, `0` errors) on ESP-IDF `v5.5.6` using only `#include "usos.h"` + `USOS_ADAPTER(...)`.
- **Distribution Validation Report:** Created `docs/testing/USOS_Distribution_Validation_Report.md`.

---

## [Phase 4-1 — Stage 14: Documentation, Packaging & Phase 1 Freeze (Complete)] — 2026-12-27

### What We Built
- **ESP-IDF Component Packaging (`idf_component.yml`):** Packaged USOS (`v1.0.0`, `esp32`, `idf >= 5.5.0`) as a self-contained reusable ESP-IDF component.
- **External Zero-Code Acceptance Test (`examples/stage14_zero_code_acceptance/`):** Verified a standalone ESP-IDF application consuming `USOS` via `EXTRA_COMPONENT_DIRS` + `REQUIRES USOS` with **only** `#include "usos.h"` + `USOS_ADAPTER(...)` and an empty `app_main()` loop.
- **Phase 1 Freeze Documentation:** Created `docs/testing/Stage14_Phase1_Freeze_Report.md` and synchronized `ROADMAP.md`, `SRS.md`, `ARCHITECTURE.md`, `Test_Strategy.md`, `README.md`, and `CHANGELOG.md`.

### Verification Results
- **Host & Isolation:** `scripts/check_platform_isolation.ps1` passed (`0` violations); `11/11` CTest suites passed in `1.89 s`.
- **ESP-IDF `v5.5.6` Build:** `usos_stage14_zero_code_acceptance.bin` built cleanly (`0x3aea0` B, `77%` partition free, `0` errors).
- **Phase 1 Status:** **FROZEN (Stages 1–14 Complete)**; `Physical Hardware Validation Pending` for Phase 4-2.

---

## [Phase 4-1 — Stage 13: Multi-Sensor Integration & Scalability Testing (Complete)] — 2026-12-26

### What We Built
- **Stage 13 Host Scalability Unit Tests (`tests/unit/test_stage13.c`):** Added progressive scaling tests (`4 → 8 → 12 → 16` sensors), shared `I2C0`/`ADC1` and multi-instance coexistence checks, and 16-sensor single-fault isolation verification (`s1_bmp180` → `USOS_REC_STATE_ISOLATED` while 15 sensors remain `HEALTHY` with `0` queue drops).
- **6 Zero-Code Multi-Sensor Wokwi Examples (`examples/stage13_scalability/`):** Created Configurations A–F (`config_a_environmental`, `config_b_shared_i2c`, `config_c_analog`, `config_d_digital_pulse`, `config_e_mixed_fault_isolation`, `config_f_scale_16`) using only `#include "usos.h"` + `USOS_ADAPTER(...)`.
- **Stage 13 Benchmark Report:** Created `docs/testing/Stage13_Scalability_Benchmark_Report.md`.

### Verification Results
- **Host & Isolation:** `scripts/check_platform_isolation.ps1` passed (`0` violations); `11/11` CTest suites (`stage2`–`stage13`) passed in `0.39 s`.
- **ESP-IDF `v5.5.6` Build Status:** **6/6** Stage 13 configurations built cleanly (`224,160 B`–`246,656 B`; `16`-sensor `config_f_scale_16` uses `246,656 B` with `76%` partition free).
- **Wokwi & Hardware Status:** **6/6 Configurations A–F Wokwi Validated** (with `ldr_driver` `usos_pal_adc` sharing, `bmp280_driver` `usos_pal_i2c` sharing, and ordered `[STAGE13-*]` snapshot logging); `Physical Hardware Validation Pending`.

---

## [Phase 4-1 — Stage 12: Individual Sensor Verification (Complete — 12/12 Wokwi Verified)] — 2026-12-26

### What We Built & Fixed
- **Per-Sensor Observation Summary (`src/observation/usos_observation.c`):** Added `USOS_SENS` per-channel live reading, unit, validity, and error summary logging inside `usos_observation_tick()` (`#if USOS_OBS_LOG_SUMMARY`) so zero-code applications display live sensor channels automatically.
- **12 Zero-Code Wokwi Verification Examples (`examples/stage12_sensor_verification/*`):** Verified standalone ESP-IDF + Wokwi projects (`dht22`, `hcsr04`, `ldr`, `bmp180`, `ntc`, `mpu6050`, `pir_hcsr501`, `mq2`, `mfrc522`, `potentiometer`, `joystick`, `pushbutton`) using only `#include "usos.h"` + `USOS_ADAPTER(...)` with zero driver files in `examples/`. Documented `BMP280` as `UNSUPPORTED IN WOKWI`; removed/deferred `DS18B20` and `HX711` Stage 12 verification instances.
- **Stage 12 Root-Cause Fixes:** Fixed sensor init ordering in `src/integration/usos_startup.c` (moved `usos_registry_init_sensors()` before `usos_pal_task_start()`), cached `s_info` in `platform/esp32/identity/usos_pal_identity_esp32.c`, and excluded `USOS_PAL_ERR_UNSUPPORTED` (`-2`) from triggering `USOS_FAULT_WATCHDOG` in `src/reliability/usos_fault_detector.c`.
- **Manual Wokwi Verification Guide & Report:** Updated `docs/testing/Stage12_Manual_Wokwi_Verification_Guide.md`, `docs/testing/stage12/README.md`, and `docs/testing/Stage12_Sensor_Verification_Report.md` with captured `docs/testing/stage12/*_log.txt` evidence.

### Verification Results
- **Host & Isolation:** `scripts/check_platform_isolation.ps1` passed (`0` violations) and `10/10` CTest suites (`stage2`–`stage11`) passed under `-std=c11 -Wall -Wextra -Werror`.
- **Wokwi Simulation Status:** **12/12** active Stage 12 sensors (`dht22`, `hcsr04`, `ldr`, `bmp180`, `ntc`, `mpu6050`, `pir_hcsr501`, `mq2`, `mfrc522`, `potentiometer`, `joystick`, `pushbutton`) are **WOKWI VERIFIED** (`err=0`, live Wokwi input tracking recorded in `docs/testing/stage12/*_log.txt`). `DS18B20` & `HX711` deferred/removed from Stage 12; `BMP280` `UNSUPPORTED IN WOKWI`; `Physical Hardware Validation Pending`.

---

## [Phase 4-1 — Stage 11: Sensor Driver and Adapter Expansion] — 2026-12-26

### What We Built
- **11 New PAL-Compliant ESP32 Drivers (`drivers/esp32/`):** Implemented per-instance drivers (`*_dev_t`, zero mutable global state) using Stage 10 PAL (`usos_pal_hw.h`, `usos_pal_platform.h`, `usos_pal_rtos.h`): `DS18B20` (1-Wire + CRC-8), `BMP180` (I2C, separate from `BMP280`), `NTC Thermistor` (ADC Beta equation), `MPU6050` (I2C 7-ch accel/gyro/temp), `PIR HC-SR501` (GPIO + warmup), `Potentiometer` (ADC raw/%), `Analog Joystick` (2x ADC + GPIO), `Pushbutton` (GPIO + debounce), `MQ-2` (ADC raw/volts), `HX711` (24-bit signed GPIO), and `MFRC522` (SPI + HW reset).
- **Repeated-START I2C PAL Extension:** Added `usos_pal_i2c_tx_rx()` in `include/usos_pal_hw.h`, `platform/esp32/i2c/`, and `platform/mock/` for atomic register reads.
- **Full 15-Sensor Adapter & Macro Binding (`drivers/adapters/usos_builtin_adapters.c`, `include/usos.h`, `CMakeLists.txt`):** Registered all 15 drivers in `libUSOS.a` with per-instance adapter slot allocation and declarative `USOS_SENSOR_*` macros.

### Verification Results
- **Dependency Isolation & Host Unit Tests (`-std=c11 -Wall -Wextra -Werror`):** `check_platform_isolation.ps1` passed (`0` violations) and `10/10` CTest suites (`stage2_unit_tests` through `stage11_unit_tests`) passed in `1.17 s`.
- **ESP-IDF `v5.5.6` Build (`examples/baseline_sensors`):** Built cleanly (`0xe6e10` B `.bin`, `10%` partition free) with all 15 drivers compiled inside `libUSOS.a`. **Stage 12 Wokwi Verification & Physical Hardware Validation Pending**.

---

## [Phase 4-1 — Stage 10: Platform Abstraction Layer and ESP32 Platform Identity] — 2026-12-26

### What We Built
- **Platform Identity & Capability Discovery (`include/usos_pal_platform.h`, `platform/common/usos_pal_common.c`, `platform/esp32/identity/usos_pal_identity_esp32.c`, `Kconfig`):** Added `usos_platform_info_t`, runtime MCU/flash/core/frequency discovery (`esp_chip_info()`, `esp_flash_get_size()`), explicit compile-time `CONFIG_USOS_BOARD_*` selection with MCU validation (no false board inference), capability bitmask (`usos_hw_cap_t`), and pin/bus validation (including classic ESP32 ADC2+Wi-Fi and SPI-flash pin guards).
- **Separated ESP32 & Mock PAL Backends (`platform/esp32/*`, `platform/mock/usos_pal_mock.c`, `include/usos_pal_hw.h`, `include/usos_pal_rtos.h`):** Replaced legacy `platform/esp32_freertos/` with modular `gpio/`, `adc/`, `i2c/`, `spi/`, `uart/`, `onewire/`, `rtos/`, `reset/`, and `telemetry/` modules; implemented interface-aware `usos_pal_bus_recover()` (I2C/SPI/UART recovery; explicit `USOS_PAL_ERR_UNSUPPORTED` on GPIO/ADC/1-Wire), `usos_pal_wdt_init/feed/status()`, `usos_pal_hw_reset()`, and static PAL mutexes.
- **Telemetry PAL & Strict Dependency Isolation (`include/usos_pal_telemetry.h`, `src/telemetry/`, `scripts/check_platform_isolation.ps1`):** Isolated all FreeRTOS task/semaphore and ESP-IDF Wi-Fi/MQTT dependencies behind `usos_pal_telemetry.h` and `usos_pal_rtos.h` so generic `src/` and `include/` contain **0** direct `freertos/*` or `esp_*` includes.

### Verification Results
- **Dependency Isolation (`scripts/check_platform_isolation.ps1`):** Passed (`0` forbidden includes in `src/` and `include/`).
- **Host Unit Tests (`-std=c11 -Wall -Wextra -Werror`):** `9/9` CTest suites (`stage2_unit_tests` through `stage10_unit_tests`) passed in `1.02 s`.
- **ESP-IDF `v5.5.6` Build (`examples/baseline_sensors`):** Built cleanly (`0xe6cc0` B `.bin`, `10%` partition free) with `platform/common/` and `platform/esp32/*/` compiled into `libUSOS.a` and zero application-side platform glue. **Physical Hardware Validation Pending**.

---

## [Phase 4-1 — Stage 9: Scalable Sensor Abstraction and Multi-Channel Data Model] — 2026-12-26

### What We Built
- **Generic Classification & Multi-Channel Model (`include/usos_types.h`, `Kconfig`):** Added `usos_sensor_category_t`, `usos_sensor_caps_t`, `USOS_BUS_1WIRE`, `USOS_MAX_CHANNELS = 8`, `usos_sensor_sample_t` (`FLOAT`/`INT32`/`BOOL`, per-channel validity and units), `channel_idx` in `usos_obs_event_t`, and expanded `USOS_MAX_SENSORS` default from `8` to `16`.
- **Scalable Registry & Port-Aware Bus Stats (`src/registry/usos_registry.c`, `src/observation/usos_hw_monitor.c`, `src/observation/usos_sensor_monitor.c`):** Added duplicate sensor ID rejection (`-3`), invalid `channel_count` rejection (`-4`), `usos_registry_init_sensors()`, per-`(bus_type, bus_port)` hardware bus tracking (`USOS_MAX_BUS_INSTANCES = 12`), and per-channel range/NaN validation without double-counting `total_reads` on secondary channels.
- **Tier-2 Instance Dispatch & USOS-Owned Drivers (`src/integration/usos_wrappers.c`, `src/integration/usos_startup.c`, `drivers/`):** Implemented `usos_adapter_read()` and `usos_adapter_poll_due()` for automatic Tier-2 multi-channel polling in `usos_supervisor_task`, migrated all 4 ESP32 drivers (`dht22`, `bmp280`, `hcsr04`, `ldr`) out of `examples/baseline_sensors/main/drivers/` into `drivers/{interfaces,adapters,esp32/...}/` inside the `USOS` component, and updated `examples/baseline_sensors/main/main.c` to strict zero-code integration (`#include "usos.h"` + `USOS_ADAPTER(...)`).

### Verification Results
- **Host Unit Tests (`-std=c11 -Wall -Wextra -Werror`):** `8/8` CTest suites (`stage2_unit_tests` through `stage9_unit_tests`, including multi-channel `DHT22`, multi-instance isolation, 7-channel mock `MPU6050`, shared-bus port separation, and capacity `16` bounds) passed in `0.28 s`.
- **ESP-IDF `v5.5.6` Build (`examples/baseline_sensors`):** Built cleanly (`0xe6220` B `.bin`, `10%` partition free) with all 4 drivers and `usos_builtin_adapters.c` compiled inside `libUSOS.a` and zero local driver files in `examples/baseline_sensors/main/`. **Physical Hardware Validation Pending**.

---

## [Phase 1 Extension Architecture — Stages 9–14 Design & ADRs] — 2026-12-25

### Architectural Refinement & Documentation (No Code Changes)
- **Repository Audit & Gap Analysis:** Audited `src/`, `include/`, `platform/`, and `examples/` — confirmed core reliability engines are sensor-model-independent, and identified single-scalar `float` observations, Tier-1 `--wrap` multi-instance collision, missing `USOS_BUS_1WIRE`, no-op PAL stubs, and direct FreeRTOS/ESP-IDF includes in `src/telemetry/`.
- **ADR-003 (`docs/architecture/ADR-003-Scalable-Sensor-Abstraction-and-Multi-Channel-Model.md`):** Finalized two-axis sensor categorization, capability bitmasks, statically bounded multi-channel sample (`USOS_MAX_CHANNELS = 8`), Tier-2 instance-based adapter dispatch alongside Tier-1 `--wrap`, source-level compatibility (without claiming binary ABI compatibility), and reusable `drivers/{interfaces,esp32,adapters}` separation.
- **ADR-004 (`docs/architecture/ADR-004-Platform-Identity-and-PAL-Architecture.md`):** Finalized `usos_platform_info_t` (explicit compile-time board + runtime MCU discovery), board-aware capability validation, separated PAL headers (`usos_pal_platform.h`, `usos_pal_rtos.h`, `usos_pal_hw.h`, `usos_pal_telemetry.h`), and `platform/{common,esp32,mock}` isolation.
- **Updated Specifications & Plans:** Synchronized `ARCHITECTURE.md`, `SRS.md` (`SCL-001`–`SCL-006`, `PLT-001`–`PLT-003`), `ROADMAP.md` (added Phase 1 Stages 9–14, keeping Phase 2 separate), `USOS Complete Project Design.md`, `Test_Strategy.md`, and `README.md`—establishing complete USOS ownership of `drivers/` and `platform/`, zero-code application integration (`#include "usos.h"` + `USOS_ADAPTER(...)`), and Stage 14 reusable component packaging. *(All Stage 9–14 items remain `PLANNED`.)*

---

## [Phase 4-1 — Stage 8: Final Integration & DX Refactoring] — 2026-12-11

### What We Built
- **CMake Automated Wrapper Generation (`cmake/usos_cmake_helpers.cmake`):** Upgraded `usos_register_adapter()` to validate C symbol identifiers, deduplicate repeated symbols, auto-discover `.wrapped_symbol = "..."` from `main.c` when `WRAP_SYMBOLS` is omitted, generate `${CMAKE_CURRENT_BINARY_DIR}/usos_gen/usos_generated_wrappers.c` in the build directory (only rewriting on content change for fast incremental builds), compile it into the target, and propagate `-Wl,--wrap=<symbol>` linker flags.
- **Zero-Boilerplate Reference Examples:** Removed all manual `__wrap_*`, `__real_*`, and trampoline boilerplate from `examples/baseline_sensors/main/main.c`, `examples/stage2_wrap_proof/main/main.c`, `examples/stage4_fault_injection/main/main.c`, `examples/stage5_fault_injection/main/main.c`, and `examples/stage6_adaptive/main/main.c`.
- **Stage 8 Host Unit Tests (`tests/unit/test_stage8.c`, `test_stage8_drivers.c`):** Added tests verifying CMake wrapper generation, duplicate symbol deduplication, multi-symbol linker interception, error propagation, and invalid adapter rejection.

### Verification Results
- **Host Unit Tests (`-std=c11 -Wall -Wextra -Werror`):** `7/7` CTest suites (`stage2_unit_tests` through `stage8_unit_tests`) passed in `1.37 s`.
- **ESP-IDF `v5.5.6` Build & Symbol Verification:** `examples/baseline_sensors` built cleanly (`0xe5800` B `.bin`, identical size to Stage 7) with `xtensa-esp32-elf-nm` confirming `__wrap_app_main`, `__wrap_DHT_Read`, `__wrap_BMP280_ReadPressure`, `__wrap_HCSR04_ReadDistance`, and `__wrap_LDR_ReadRaw` in `usos_baseline_sensors.elf`.
- **Wokwi & Hardware Status:** `Wokwi Simulation Validated` (`60.6 s` run of refactored zero-boilerplate `examples/baseline_sensors` with `DHT22` `24.0→50.3°C`, `HC-SR04` `45.5→229.0→319.6cm`, `LDR` `1001→3431`, `BMP280` `COMM_FAILURE` → `ISOLATED` at `9.78 s`, adaptive `2000→4882→2000 ms`, `ram=10,315 B`, `drops=0`, and changes reflected live in the NOC dashboard); **Physical Hardware Validation Pending**.

---

## [Phase 4-1 — Stage 7: Basic Telemetry and Dashboard] — 2026-12-11

### What We Built
- **Embedded Telemetry Engine (`src/telemetry/`):** Statically allocated bounded priority queue (`usos_telemetry_queue.c`, `32` events, periodic coalescing, oldest-periodic eviction to preserve `CRITICAL` events), bounded static JSON batch serializer (`usos_telemetry_serializer.c`, `1,536 B` buffer), non-blocking `esp-mqtt` + Wi-Fi STA client (`usos_mqtt_client.c` with LWT), and `usos_tel_task` (`usos_telemetry.c`), wired cleanly into `usos_startup.c` with zero changes to `app_main()`.
- **FastAPI Backend & PostgreSQL (`dashboard/backend/`):** 9 normalized SQLAlchemy tables + Alembic migration (`0001_initial_schema.py`), background `paho-mqtt` subscriber (`usos/#`), Pydantic v2 validation & `(device_id, seq)` deduplication, paginated/time-filtered REST endpoints (`/api/devices/...`, `/api/system/overview`), and live WebSocket broadcast (`/ws/live`).
- **React + Vite NOC Dashboard (`dashboard/frontend/`):** Dark technical NOC interface (TypeScript, Tailwind CSS, shadcn/ui primitives, Recharts, Lucide) with `Overview`, `Sensors`, `Runtime`, `Faults & Recovery`, `Adaptive`, and live `ESP32` / `MQTT` / `BACKEND` / `WS` + stale-telemetry indicators.

### Verification Results
- **Host, Backend & Frontend Tests:** `6/6` CTest suites (`-std=c11 -Wall -Wextra -Werror`), `5/5` pytest tests (including C-to-Backend-to-WebSocket E2E), and `2/2` Vitest tests + `tsc -b && vite build` passed.
- **ESP-IDF `v5.5.6` & Live Wokwi E2E:** `examples/baseline_sensors` (`940,032 B` `.bin`) streamed live over `Wokwi-GUEST` → `mqtt://broker.hivemq.com:1883` → FastAPI → PostgreSQL → React NOC in a `138.8 s` run (`0.4%` `usos_task`, `0.5%` `usos_tel_task`, `tel_q hwm=20/32`, `drops=0`, `10,315 B` core RAM / `42.2 KB` total USOS+Telemetry static RAM). See `docs/testing/Stage7_Telemetry_Benchmark_Report.md`. **Physical Hardware Validation Pending**.

---

## [Pre-Stage 7 — Real Sensor Hardware Drivers Integration] — 2026-12-04

### What We Built
- **Modular Hardware Drivers (`examples/baseline_sensors/main/drivers/`):** Replaced simulated `drivers.c` values with genuine ESP-IDF v5.5.6 hardware drivers:
  - **DHT22 (`dht22_driver.c`):** Single-wire `GPIO 4` timing protocol, 40-bit sampling, 8-bit checksum validation, bounded timeouts, and `dht22_driver_reinit()`.
  - **BMP280 (`bmp280_driver.c`):** `driver/i2c_master.h` on `I2C_NUM_0` (`SDA=21`, `SCL=22`, `0x76`), chip ID (`0x58`) check, calibration read, Bosch 32/64-bit integer compensation, NACK/timeout error mapping, and `bmp280_driver_reinit()`.
  - **HC-SR04 (`hcsr04_driver.c`):** `TRIG=GPIO 5` (`10 us` pulse), `ECHO=GPIO 18` (`esp_timer_get_time()` bounded `30 ms` timeout), `[2, 400] cm` range check, and `hcsr04_driver_reinit()`.
  - **LDR (`ldr_driver.c`):** `esp_adc/adc_oneshot.h` on `GPIO 34` (`ADC_UNIT_1`, `ADC_CHANNEL_6`, `ADC_ATTEN_DB_12`), raw `0–4095` + voltage conversion, and `ldr_driver_reinit()`.
- **Layer 2 Facade & Adapter Integration:** Kept `DHT_Read`, `BMP280_ReadPressure`, `HCSR04_ReadDistance`, `LDR_ReadRaw` unchanged for `--wrap` interception, added extended interfaces (`DHT_ReadAll`, `BMP280_ReadAll`, `LDR_ReadVoltage`), and wired `.reinit_fn` callbacks in `USOS_ADAPTER`.
- **Wokwi Wiring & Guide:** Wired `ultrasonic1` and added `ldr1` + `10 kΩ` `r1` voltage divider in `examples/baseline_sensors/diagram.json`; created `docs/testing/Wokwi_Real_Drivers_Validation_Guide.md`.

### Verification Results
- **Host Unit Tests (`-Wall -Wextra -Werror`):** `test_stage2` through `test_stage6` all passed 100%.
- **ESP-IDF Build (`v5.5.6`):** `examples/baseline_sensors` built cleanly with 0 warnings (`145,102 B` Flash, `23,084 B` DRAM, `55,263 B` IRAM, `210,753 B` total image; `+192 B` DRAM / `+1,212 B` IRAM / `+31,376 B` Flash vs. simulated drivers from ESP-IDF ADC/I2C HAL + `libmain.a` `3,693 B`; `libUSOS.a` unchanged at `10,311 B`).
- **Wokwi & Hardware Status:** `examples/baseline_sensors` validated in a `169.4 s` Wokwi run (`DHT22` `24.0→60.5→-15.1→80.0→52.0°C` & `40.0→91.5%`, `HC-SR04` `45.5→403.5→30.3cm` + `OUT_OF_RANGE`, `LDR` `1001→4000→78`, `BMP280` genuine I2C NACK `rc=-1` → Stage 5 `ISOLATED` at `8.64 s` while other sensors continued at `heap=291,368 B`, `cpu=0.4%–2.5%`, `drops=0`, `hwm=1,668 B`); **Physical Hardware Validation Pending**.

---

## [Phase 4-1 — Stage 6: Adaptive Sampling Engine] — 2026-12-03

### What We Built
- **Adaptive Policy (`src/adaptive/usos_adaptive_policy.c`):** Platform-independent integer-arithmetic policy evaluating 4 inputs — rate-of-change (`rate_of_change` from Stage 3), health state (`HEALTHY`/`DEGRADED`/`FAULT`/`RECOVERY` from Stage 4), recent fault history (`usos_fault_history_*`), and CPU/heap resource pressure — with hysteresis streaks and strict clamping to `[min_rate_ms, max_rate_ms]` or fixed `required_rate_ms` when `adaptive_allowed == false`.
- **Adaptive Engine & Trace Ring Buffer (`src/adaptive/usos_adaptive_engine.c`):** 6-mode state machine (`NORMAL`, `STABLE`, `HIGH_ACTIVITY`, `DIAGNOSTIC`, `RESOURCE_CONSTRAINED`, `FIXED`), static `CONFIG_USOS_ADAPT_TRACE_SIZE` (default `16`) trace ring buffer for Stage 7 MQTT, `[USOS_ADAPT]` change logging, and registry `current_interval_ms` updates.
- **Middleware Integration:** Wired into `usos_startup.c`, `usos_observation.c` (immediate event response on faults/degradation + periodic `decision_period_ms` evaluation), `usos_resource_monitor.c`, and `CMakeLists.txt`.
- **Tests & Wokwi Example:** Added `tests/unit/test_stage6.c` (28+ checks including cache invalidation & diagnostic recovery) and `examples/stage6_adaptive/` (Scenarios A–D: stable back-off, DHT rapid change, BMP cache-invalidated fault diagnostic, LDR stable/changing).
- **BMP Cache-Masked Fault Fix:** Added `usos_registry_invalidate_cache()` and per-sensor `cache_hits`/`cache_misses` counters in `usos_registry.c` so cached sensors can be forced to hit the real driver during controlled fault windows while preserving pass-through default (`cache_enabled == false`).

### Why We Made These Choices
- **Integer step-up/step-down arithmetic:** Avoids `libm` Flash/CPU overhead while keeping interval adjustments deterministic (`step_up_pct=25%`, `step_down_pct=50%`) and bounded.
- **Diagnostics never suppressed by resource throttling:** CPU/heap pressure only throttles `HEALTHY` non-faulted sensors; `FAULT`, `DEGRADED`, `RECOVERY`, and fault bursts always retain diagnostic priority.
- **Opt-in cache preservation:** `cache_enabled == false` remains the default pass-through behavior; adaptive interval changes only skip hardware transactions when `cache_enabled == true` and `cache_valid == true`.

### Verification Results
- **Host Unit Tests (`-Wall -Wextra -Werror`):** `test_stage2` through `test_stage6` all passed 100%.
- **ESP-IDF Build (`v5.5.6`):** `examples/baseline_sensors` (`113,726 B` Flash, `22,892 B` DRAM, `libUSOS.a` = `10,311 B` DRAM, `+752 B` DRAM / `+2,796 B` Flash vs. Stage 5) and `examples/stage6_adaptive` (`114,506 B` Flash, `22,908 B` DRAM, `0x2bb30` B `.bin`) built cleanly.
- **Initial Wokwi Run (`51.1 s`):** Validated `500 → 4000 ms` back-off, **77.2%** (`DHT`) and **80.2%** (`BMP`) driver transaction reduction, `DHT` rapid-change step-down (`4000 → 2000 → 1000 ms`) + recovery, `1000 ms (FIXED)` on `HCSR`, `293,668 B` steady free heap, `0.7%–1.6%` CPU, `0` drops, and `2,100 B` stack HWM.
- **Corrected Wokwi Run (`53.5 s`, `cyc=104`, `calls=105`):** Validated all 4 scenarios (`A`–`D`) + fixed-rate enforcement: `DHT` & `LDR` achieved **77.1%** tx reduction (`tx=24, hit=81`), `BMP` cache invalidation at `cyc=54` forced real driver reads → `TIMEOUT`/`COMM_FAILURE` → `DIAGNOSTIC (500 ms)` → `RECOVERY` → `HEALTHY` → back-off to `2977 ms` (**44.8%** overall tx reduction, `tx=58, hit=49`), `HCSR` stayed `1000 ms (FIXED)` (`tx=105`), `heap=293,604 B`, `cpu=0.8%–2.1%`, `drops=0`, `hwm=2,100 B`; **Physical Hardware Validation Pending**.

---

## [Phase 4-1 — Stage 5: Recovery Engine] — 2026-12-02

### What We Built
- **Recovery State Machine (`src/recovery/usos_recovery.c`):** Pure C11 per-component recovery orchestrator (`IDLE → EXECUTING → VERIFYING / COOLDOWN → ISOLATED`) with 5-tier escalation (`RETRY → REINIT_DRIVER → RESET_HW → TASK_RESTART [opt-in] → ISOLATED`), fault deduplication, and `usos_recovery_bind_retry_fn()`.
- **Bounded Recovery Policy & Sliding-Window Budget (`src/recovery/usos_recovery_policy.c`):** Enforces `max_retries`, `cooldown_ms`, `max_tier`, `task_restart_safe`, and `uint32_t`-wraparound-safe sliding-window recovery budgets (`max_recoveries_per_window` within `window_ms`).
- **Post-Recovery Verification (`src/recovery/usos_recovery_verify.c`):** Requires `verify_required_obs` fresh, non-stale, error-free, in-range observations within `verify_timeout_ms` before notifying `usos_health_engine_notify_recovery_result(..., true)` to return to `HEALTHY`.
- **PAL & Wrapper Integration:** Added `usos_pal_task_restart_safe()` (`usos_pal_hw.h`, `usos_pal_esp32.c`, `usos_pal_mock.c`), `USOS_FAULT_COMPONENT_ISOLATED`, wrapper short-circuiting for `ISOLATED` sensors (`usos_wrappers.c`), reliability tick integration (`usos_reliability.c`), and static RAM accounting (`usos_resource_monitor.c`).
- **Tests & Wokwi Example:** Added `tests/unit/test_stage5.c` (Categories A–F) and `examples/stage5_fault_injection/` (6-scenario fault-recovery demo).

### Why We Made These Choices
- **Triggering recovery in `usos_reliability_tick()` rather than synchronously in `on_sensor_event()`:** Preserves deterministic `FAULT` state observability, avoids blocking or executing driver/bus resets inside event ingestion, and keeps Stage 4 state transitions clean.
- **Dual opt-in gate for `TASK_RESTART`:** Task restart is only attempted when both `usos_sensor_config_t.task_restart_safe` and `usos_recovery_policy_t.task_restart_safe` are `true`, preventing unsafe task deletion on shared-resource tasks.
- **Short-circuiting `ISOLATED` sensors in `usos_wrap_dispatch()`:** Once a permanently failed sensor exhausts its recovery budget or tiers, callers immediately receive `-1` without blocking on dead I2C/GPIO hardware while remaining sensors continue uninterrupted.

### Verification Results
- **Host Unit Tests (`-Wall -Wextra -Werror`):** `test_stage2`, `test_stage3`, `test_stage4`, and `test_stage5` all passed 100%.
- **ESP-IDF Build (`v5.5.6`):** `examples/baseline_sensors` (`110,930 B` Flash, `22,140 B` DRAM, `libUSOS.a` = `9,562 B` static RAM, `+1,248 B` DRAM / `+3,012 B` Flash vs. Stage 4) and `examples/stage5_fault_injection` (`111,622 B` Flash, `22,148 B` DRAM, `0x2aff0` B `.bin`) built cleanly.
- **Wokwi & Hardware Status:** `examples/stage5_fault_injection/` is built and ready for Wokwi VS Code simulation (`wokwi-cli` not installed in environment); **Physical Hardware Validation Pending**.

---

## [Phase 4-1 — Stage 4: Health and Fault Engine] — 2026-12-01

### What We Built
- **Fault History Ring Buffer (`src/reliability/usos_fault_history.c`):** Static `CONFIG_USOS_FAULT_HISTORY_SIZE` (default `32`) circular buffer with zero `malloc`, overwrite counting, and chronological retrieval.
- **Health Assessment Engine (`src/reliability/usos_health_engine.c`):** Deterministic `0–100` integer scoring across 6 weighted factors (`comm`, `validity`, `latency`, `freshness`, `runtime`, `memory`), hysteresis state machine (`HEALTHY`, `DEGRADED`, `FAULT`, `RECOVERY`), system-level escalation on critical runtime/memory faults, and Stage 5 recovery hooks.
- **Fault Detection Engine (`src/reliability/usos_fault_detector.c`):** Classifies communication, NACK/bus-unavailable, timeout, excessive latency, missed samples, NaN, out-of-range, stuck readings, task starvation, low heap, stack pressure, and watchdog faults with active-fault bitmask deduplication.
- **Reliability Orchestrator (`src/reliability/usos_reliability.c`):** Wired into `usos_startup.c`, `usos_observation.c`, and `usos_resource_monitor.c`.
- **Tests & Wokwi Example:** Added `tests/unit/test_stage4.c` and `examples/stage4_fault_injection/` (20-cycle deterministic fault-injection schedule).

### Why We Made These Choices
- **Active-fault bitmask deduplication:** Without latching active faults, a disconnected sensor would flood the 32-entry ring buffer with identical errors in seconds. Latching emits one fault per occurrence and clears automatically on recovery.
- **Hysteresis + consecutive-observation streaks:** Prevents rapid `HEALTHY ↔ DEGRADED` flapping from single transient glitches while still allowing immediate `FAULT` transition on critical failures.
- **Pure integer scoring:** Avoids `libm` Flash/CPU overhead while keeping health factor breakdowns transparent (`comm`, `val`, `lat`, `fresh`, `rt`, `mem`).

### Verification Results
- **Host Unit Tests (`-Wall -Wextra -Werror`):** All Stage 2, Stage 3, and Stage 4 unit tests passed 100%.
- **ESP-IDF Build:** `examples/stage4_fault_injection` (`0x2a220` B) and `examples/baseline_sensors` (`0x2a090` B) built cleanly (`libUSOS.a` = `8,281 B` static RAM, `6,886 B` Flash).
- **Wokwi Verification ([Stage4_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage4_Benchmark_Report.md)):**
  - `baseline_sensors` ran 43s+ steady at `health=100(HEALTHY)`, `faults=0`, `cpu=0.5%`, `heap=295328B`, `ram=8313B`, `drops=0`, `hwm=2520B`.
  - `stage4_fault_injection` demonstrated `HEALTHY(99) → DEGRADED(93→90) → FAULT(89) → DEGRADED(88→94) → HEALTHY(94→96)` with `TIMEOUT`, `COMM_FAILURE`, `BUS_NACK`, `BUS_UNAVAILABLE`, `NAN_VALUE`, `OUT_OF_RANGE`, and `STUCK_VALUE` classifications.
  - Physical ESP32 sensor fault tests remain pending hardware availability.
- **Documentation Audit Correction (2026-12-01):** Audited `Stage4_Benchmark_Report.md` against the `12909e3` `.map` build (`20,892 B` DRAM / `+7,456 B` net vs. `8,313 B` gross `libUSOS.a`), qualified the 43s heap stability claim, clarified `q=0/0/16` queue metrics, labeled Conventional-vs-USOS CPU (`0%` vs `0.5%`) as indicative due to differing measurement methods, and separated Wokwi-verified faults from host-only unit-tested faults.
- **Long-Term Integration & Validation Policy Update (2026-12-01):** Recorded Phase 4-1 Stage 8 (Final Integration & Developer Experience Refactoring) to eliminate manual `__wrap_*`/`__real_*`/trampoline scaffolding so applications require only `#include "usos.h"` and `USOS_ADAPTER(...)`; standardized 3-tier validation terminology (`Host Unit Tested`, `Wokwi Simulation Validated`, `Physical Hardware Validation Pending`); and added Stage 3 vs. Stage 4 feature, resource, validation, and fault-coverage tables + interpretation to `README.md`.

---

## [Phase 4-1 — Stage 3: Observation Engine] — 2026-11-26

### What We Built
- **Observation Engine (`include/usos_observation.h`, `src/observation/usos_observation.c`):** Central orchestrator running inside `usos_supervisor_task` that consumes `usos_obs_event_t` events from `usos_obs_queue` and runs a periodic observation tick (`CONFIG_USOS_OBS_PERIOD_MS`, default `1000 ms`).
- **Four Specialized Monitors (`src/observation/`):**
  - **Sensor Monitor (`usos_sensor_monitor.c`):** Tracks total/success/error/timeout/consecutive-error counts, rolling min/max/avg latency, `NaN` and out-of-range counts, stuck-value detection, rate-of-change (`|dx/dt|`), and missed expected samples.
  - **Hardware Monitor (`usos_hw_monitor.c`):** Tracks per-bus (`GPIO`, `I2C`, `SPI`, `UART`, `ADC`) transactions, errors, NACK/timeouts, and bus availability.
  - **Runtime Monitor (`usos_runtime_monitor.c`):** Periodically snapshots FreeRTOS task count, task states, CPU %, per-task stack high-water marks, free/min heap, and watchdog status.
  - **USOS Resource Monitor (`usos_resource_monitor.c`):** Measures USOS's own overhead (`FR-005`)—static RAM bytes, `obs_queue` depth/peak/drops, `usos_task` stack high-water mark, and `usos_task` CPU %.
- **PAL & Config Extensions:** Extended `usos_pal_rtos.h`, `platform/esp32_freertos/usos_pal_esp32.c`, and `platform/mock/usos_pal_mock.c`; added `examples/baseline_sensors/sdkconfig.defaults` enabling FreeRTOS trace facility and runtime stats.
- **Stage 3 Host Unit Tests (`tests/unit/test_stage3.c`):** Added tests for sensor anomalies, bus error/recovery tracking, and runtime/resource monitoring.

### Why We Made These Choices
- **Why separate the 4 monitors in pure C11:** Keeping Sensor, Hardware, Runtime, and Resource monitors independent of FreeRTOS headers lets us test every counter, anomaly rule, and RAM calculation on a PC without hardware, while giving Stage 4 (Health & Fault Engine) clean read-only snapshots.
- **Why measure USOS's own overhead (`usos_resource_monitor`):** The central research question of USOS is whether reliability middleware can stay lightweight on constrained MCUs. Tracking static RAM, queue peaks/drops, and `usos_task` stack/CPU from Stage 3 onward makes that trade-off directly measurable.
- **Why `CONFIG_USOS_MAX_TRACKED_TASKS=24` with static `TaskStatus_t` buffer:** FreeRTOS `uxTaskGetSystemState()` returns `0` if the buffer is smaller than the total number of tasks (ESP32 SMP apps routinely run 10–18 system/Wi-Fi tasks). A static 24-entry buffer avoids `malloc` while ensuring snapshots succeed.

### How It Works & Verification Results
- **Event Flow:** Application wrapper → non-blocking `usos_pal_obs_queue_send()` (recording a drop in `usos_resource_monitor` if full) → `usos_supervisor_task` pops event → `usos_observation_process_event()` updates Sensor + Hardware monitors → periodic `usos_observation_tick()` samples Runtime + Resource monitors and logs `[USOS_OBS] ...`.
- **Host Unit Tests:** Compiled with `-Wall -Wextra -Werror` and passed all Stage 2 and Stage 3 tests (`test_sensor_monitor_metrics_and_anomalies`, `test_hw_monitor_bus_errors_and_recovery`, `test_runtime_and_resource_monitors`).
- **ESP-IDF Build:** `examples/baseline_sensors` built cleanly (`0x2c3a0` bytes, 83% app partition free) with `sdkconfig.defaults` applied—ready to observe live `[USOS_OBS]` metrics in Wokwi.

### Stage 3 Hardening & Optimization Pass (2026-11-26)
- **Bug Fixes:**
  - Included `sdkconfig.h` in `include/usos_types.h` (for `ESP_PLATFORM`) so `CONFIG_USOS_*` Kconfig values actually apply (`s_task_status_buf` verified at `864 B` for 24 tasks instead of falling back to 12).
  - Fixed dual-core ESP32 CPU % calculation in `usos_pal_esp32.c` using delta counters normalized by `IDLE` core count at `0.1%` (`permille`) resolution.
  - Fixed `obs_queue_peak` sampling by recording interval peak inside `usos_pal_obs_queue_send()` before draining, and added exact `7,411 B` self-RAM accounting across registry, observation, startup, and PAL.
- **Optimizations Applied:**
  - Packed `usos_obs_event_t` from `28 B` → `20 B`, set default `USOS_OBS_QUEUE_LEN=16` (`896 B` → `320 B` queue storage), removed unused `USOS_BUS_NONE` slot (`-32 B`), replaced `vsnprintf` + `buf[160]` in `usos_pal_log()` with `vprintf`, and replaced `libm` `isnan`/`isinf`/`fabsf` with inline IEEE-754 checks.
  - **Measured Result:** Flash overhead vs. `conventional_baseline` dropped from **`+17,256 B` → `+4,340 B`** (`libc.a` delta dropped from `+13,447 B` to `+138 B`), and `usos_baseline_sensors.bin` shrank from `0x2c3a0` to `0x29130` (`-12.6 KB`).
  - **Live Wokwi Verification ([Stage3_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage3_Benchmark_Report.md)):** USOS reported `tasks=6`, `cpu=0.4%`, `heap=296240B` (exact `-6,544 B` vs. `302784B` conventional), `ram=7411B` (exact match to `libUSOS.a`), `drops=0`, and `hwm=2540B` (`62%` stack margin).

---

## [Phase 4-1 — Stage 2: Integration Layer] — 2026-11-26

### What We Built
- **Build System & Repository Setup:** Added the MIT `LICENSE`, ESP-IDF component `CMakeLists.txt`, `Kconfig` (compile-time limits for max sensors, queue size, and task stack/priority), and `cmake/usos_cmake_helpers.cmake` (`usos_register_adapter()`).
- **Single-Header Declarative API (`include/`):** Created `usos.h`, `usos_types.h`, `usos_registry.h`, `usos_pal_rtos.h`, and `usos_pal_hw.h` so an application integrates USOS using only `#include <usos.h>` and `USOS_ADAPTER(...)`.
- **Static Sensor Registry (`src/registry/usos_registry.c`):** Fixed-size table tracking each sensor's configuration, health state, current sampling interval, fault count, and cache state.
- **Startup & Driver Interception (`src/integration/`):**
  - `usos_startup.c`: Intercepts `app_main()` via `__wrap_app_main()` to initialize USOS before user code runs.
  - `usos_wrappers.c`: Generic `usos_wrap_dispatch()` measuring driver latency, updating the registry, pushing observation events, and enforcing caching rules.
- **Platform Abstraction Layer (`platform/`):**
  - `platform/esp32_freertos/usos_pal_esp32.c`: FreeRTOS static task/queue implementation (`xTaskCreateStatic`, `xQueueCreateStatic`) and ESP32 timer/heap/GPIO hooks.
  - `platform/mock/usos_pal_mock.c`: Software mock of the RTOS/HW layer for running unit tests on a PC.
- **Examples & Tests:**
  - `examples/stage2_wrap_proof/`: Minimal ESP-IDF project proving `--wrap=app_main` and `--wrap=DHT_Read` (alongside an unwrapped function `Sensor_UnwrappedPing`).
  - `examples/baseline_sensors/`: 4-sensor demo (DHT22, BMP280, HC-SR04, LDR) with zero `USOS_*` calls inside `app_main()`, configured for Wokwi simulation.
  - `tests/unit/test_stage2.c`: Host unit tests for registry bounds, pass-through default, and opt-in caching rules.

### Why We Made These Choices
- **Why `--wrap=app_main` instead of GCC constructors (`__attribute__((constructor))`):** GCC constructors run too early—before the FreeRTOS scheduler starts and in an unpredictable order across files. Wrapping `app_main` runs *after* FreeRTOS is active and all static data is ready, while still sparing the developer from calling `USOS_Init()`.
- **Why static memory allocation (`xTaskCreateStatic`, `xQueueCreateStatic`):** Microcontrollers with limited RAM suffer from heap fragmentation if middleware allocates/frees memory repeatedly. Static allocation makes USOS's RAM footprint 100% predictable at compile time.
- **Why pass-through by default (`cache_enabled = false`):** Returning cached sensor values silently changes how fresh the application's data is, which can be dangerous for timing-sensitive or safety-critical sensors. Pass-through preserves original behavior; caching is strictly opt-in.
- **Why a Platform Abstraction Layer (PAL):** Keeping FreeRTOS/ESP-IDF calls out of `src/registry/` allows core logic to compile and run unit tests on a Windows PC in seconds without flashing hardware.

### How It Works & Key Lessons Learned
1. **Linker `--wrap` requires separate `.c` files:** When we first put `DHT_Read()` and `app_main()` in the same `main.c` file, Wokwi did not print the wrapper message! GCC optimized/inlined the call inside `main.c` before the linker ever saw it. Moving drivers into `drivers.c` created an external symbol reference between `.obj` files, which `ld --wrap=DHT_Read` successfully redirected to `__wrap_DHT_Read`.
2. **ESP-IDF component naming is case-sensitive:** Because our root folder is named `USOS`, `main/CMakeLists.txt` needed `REQUIRES USOS` (not `usos`).
3. **Fail-closed integration:** If a developer includes `<usos.h>` without calling `usos_register_adapter()` in CMake, `#ifndef USOS_CMAKE_ADAPTER_REGISTERED` triggers a clear compile error instead of silently running without USOS.
4. **MinGW GCC space-in-path quirk on Windows:** WinLibs `gcc.exe` installed under `C:\Users\Ahana Banerjee\...` failed in CMake because `ld.exe` split `default-manifest.o`'s path at the space. Using a custom `-specs` file without `default-manifest.o` let us compile and run all host unit tests cleanly.

### Verification Results
- **Host Unit Tests:** All 3 test groups passed (`test_registry_init_and_bounds`, `test_passthrough_default`, `test_opt_in_caching_and_init_fail_guard`).
- **ESP-IDF Builds & Disassembly:** Both `stage2_wrap_proof` and `baseline_sensors` built cleanly; `xtensa-esp32-elf-objdump` confirmed `app_main` calls `__wrap_DHT_Read` and `Sensor_UnwrappedPing` directly.
- **Wokwi Simulation:** Serial monitor output verified USOS initialization, single `app_main` entry, and `[PROOF] __wrap_DHT_Read intercepted call!` on `stage2_wrap_proof`, plus 4-sensor readings on `baseline_sensors`.

---

## [Phase 4-1 — Stage 1: Architecture & Specification] — 2026-11-25

### What We Built
- Established the complete engineering baseline before writing any C/C++ code:
  - **Primary Docs:** `SRS.md` (requirements with unique IDs `FR-*`, `NFR-*`, `ADP-*`, etc.), `ARCHITECTURE.md` (12-module layered design + Mermaid diagrams), `ROADMAP.md` (Phase 4-1 & 4-2 milestones), and `README.md` (project overview tailored for B.Tech 4th Year ECE Major Project).
  - **Supporting Docs:** `CONTRIBUTING.md`, `.gitignore`, `docs/design/API_Specification.md`, `docs/testing/Test_Strategy.md`, `docs/architecture/ADR-001` & `ADR-002`, and `STAGE_1_REVIEW.md`.

### Why We Did Documentation First
- Embedded middleware touches hardware, RTOS tasks, and application code simultaneously. Defining exact module boundaries, non-goals, and data contracts upfront prevents tight coupling and gives clear metrics for the final B.Tech project evaluation (comparing a Conventional Fixed-Rate System vs. USOS).

### Key Decisions & Corrections
- **ESP-IDF with CMake over PlatformIO:** Chosen because ESP-IDF exposes FreeRTOS runtime stats (`sdkconfig`), native `-Wl,--wrap` linker control, Task Watchdog APIs, and `idf.py size-components` for measuring overhead.
- **Realistic 3-tier driver interception:** Instead of claiming "universal magic interception" (impossible for `static inline` or C++ methods), USOS uses (1) linker `--wrap` for C drivers, (2) explicit wrappers/shims for C++/inline drivers, and (3) HAL/bus hooks.
- **Adaptive sampling interval semantics:** Standardized `min_rate_ms` as the **minimum interval (fastest sampling)** and `max_rate_ms` as the **maximum interval (slowest sampling)**. Stable operation *increases* the interval toward `max_rate_ms` to save resources; rapid changes or degraded health *decrease* it toward `min_rate_ms`.
- **Safe task recovery & no mandatory ML:** FreeRTOS task restart is opt-in only (`task_restart_safe = true`) to avoid leaking mutexes/heap, and Phase 4-1 core uses deterministic algorithms (TinyML is optional in Phase 4-2).
