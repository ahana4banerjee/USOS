# USOS Test and Experimental Evaluation Strategy

**Document Version:** 1.0.0  
**Status:** Frozen — Stage 1 Baseline  
**References:** [SRS.md](file:///d:/Projects/College/USOS/SRS.md) (`TST-001`–`TST-004`, `PRF-001`–`PRF-006`) | [Roadmap.md](file:///d:/Projects/College/USOS/Roadmap.md)

---

## 1. Testing Pyramid

| Level | Scope | Tools | Target Environment | Standardized Status Term |
| :--- | :--- | :--- | :--- | :--- |
| **1. Host Unit Tests** | Health scoring, hysteresis, fault rules, adaptive clamping, recovery state machine, ring buffers. | Host C tests, CMake, GCC | Host OS (CI, no hardware) | `Host Unit Tested` |
| **2. Simulation Integration** | Full USOS + FreeRTOS + virtual sensors (DHT22, BMP280, HC-SR04, LDR) + fault injection. | Wokwi ESP32 Simulator | Virtual ESP32 | `Wokwi Simulation Validated` |
| **3. Hardware-in-the-Loop** | Physical ESP32 + real sensors, real I2C NACKs, disconnected wires, Wi-Fi drop tests. | ESP32, Logic Analyzer / Serial | Physical Bench | `Physical Hardware Validation Pending` |
| **4. End-to-End Dashboard** | MQTT → FastAPI → PostgreSQL → React UI verification. | Mosquitto, pytest, Playwright/manual | Host + ESP32 | Planned (Stage 7) |

---

## 2. Fault Injection Scenarios (Mandatory Validation)

1. **DHT22 Disconnected / Checksum Error:** Verify `COMM_TIMEOUT` / invalid value detection, bounded retry → reinit → `ISOLATED` without infinite loop.
2. **BMP280 I2C Bus Hang / NACK:** Verify I2C error counter, bus recovery (`usos_pal_bus_recover`), and return to `HEALTHY`.
3. **HC-SR04 Echo Timeout / Out-of-Range:** Verify `TIMEOUT` and `OUT_OF_RANGE` fault classification.
4. **LDR Stuck / Rail Short (0 or 4095):** Verify stuck/range fault detection.
5. **Runtime Memory / Stack Stress:** Allocate controlled heap pressure / deep stack task to verify `MEMORY_PRESSURE` and `STACK_NEAR_OVERFLOW` alerts.
6. **MQTT / Wi-Fi Disconnect:** Drop broker connection and verify local observation, adaptation, and recovery continue uninterrupted (`FR-004`).

---

## 2.1 Stage 3 Observation & Overhead Validation Procedures

1. **Kconfig Propagation Check:** Inspect `libUSOS.a` `.bss` symbol sizes (`s_task_status_buf`, `s_obs_queue_storage`) via `esp_idf_size --archive_details libUSOS.a` to confirm `sdkconfig.h` values are applied.
2. **Queue Burst & Drop Check:** Fill `usos_obs_queue` to capacity, trigger overflow drops, drain before `usos_observation_tick()`, and verify `obs_queue_interval_peak`, `obs_queue_peak`, and `obs_queue_drops`.
3. **Dual-Core CPU Permille Check:** Verify `total_cpu_permille` (`0.1%` resolution) normalizes across `portNUM_PROCESSORS` and handles counter wrap-around.
4. **Conventional vs. USOS Size Diff:** Run `esp_idf_size --archives --diff` between `examples/conventional_baseline` and `examples/baseline_sensors`.

## 2.2 Stage 4 Health & Fault Validation Procedures

1. **Host Unit Tests (`tests/unit/test_stage4.c`) [`Host Unit Tested`]:** Validate fault history ring buffer capacity/overwrite/chronological order, hysteresis state transitions (`HEALTHY → DEGRADED → FAULT → RECOVERY → HEALTHY`), deduplicated active-fault latching, and all sensor/bus/runtime/memory/stack fault classes.
2. **Wokwi Fault Injection (`examples/stage4_fault_injection/`) [`Wokwi Simulation Validated`]:** Run deterministic 30-cycle fault-injection schedule (I2C NACK, DHT22 NaN + out-of-range, HC-SR04 timeout, LDR stuck) and verify `[USOS_FLT]` and `[STAGE4]` factor breakdown logs.
3. **Physical Hardware [`Physical Hardware Validation Pending`]:** Real ESP32 + physical sensor fault injection will be executed once hardware is arranged.

## 2.3 Stage 5 Recovery Engine Validation Procedures

1. **Host Unit Tests (`tests/unit/test_stage5.c`) [`Host Unit Tested`]:** Validate 6 categories: (A) transient fault recovery via `RETRY` + verification, (B) full tier escalation (`RETRY → REINIT_DRIVER → RESET_HW`), (C) cooldown timing + sliding-window budget + `uint32_t` wraparound, (D) post-recovery verification stale-observation rejection and timeout, (E) `TASK_RESTART` opt-in safety gate, and (F) `ISOLATED` short-circuiting with multi-sensor independence.
2. **Wokwi Fault Injection (`examples/stage5_fault_injection/`) [`Built — Ready for Wokwi VS Code Run`]:** 6-scenario deterministic recovery demo (transient I2C, permanent disconnect → `ISOLATED`, driver reinit, HW reset, budget exhaustion, multi-sensor isolation).
3. **Physical Hardware [`Physical Hardware Validation Pending`]:** Real ESP32 + physical sensor recovery testing pending hardware availability.

## 2.4 Stage 6 Adaptive Sampling Validation Procedures

1. **Host Unit Tests (`tests/unit/test_stage6.c`) [`Host Unit Tested`]:** Validate all 28+ checks: stable back-off, rapid change step-down, `DEGRADED`/`FAULT`/`RECOVERY` transitions, `min_rate_ms`/`max_rate_ms` clamping, `adaptive_allowed == false` (`required_rate_ms`) enforcement, fault history bursts, CPU/heap pressure without suppressing critical diagnostics, hysteresis, opt-in cache vs. pass-through, `usos_registry_invalidate_cache()` forced cache miss & diagnostic recovery, LDR moderate vs. stable inputs, and independent per-sensor intervals.
2. **Wokwi Adaptive Demo (`examples/stage6_adaptive/`) [`Wokwi Simulation Validated`]:** 4-scenario demo (`53.5 s` run: Scenario A: stable transaction reduction; Scenario B: DHT rapid change; Scenario C: BMP cache-invalidated fault diagnostic + recovery; Scenario D: LDR stable/changing) measuring `calls`, `tx`, `cache_hits`, `cache_misses`, CPU %, heap, and stack HWM.
3. **Physical Hardware [`Physical Hardware Validation Pending`]:** Real ESP32 + physical sensor adaptive benchmarking pending hardware availability.

## 2.5 Real Hardware Sensor Driver Validation (`examples/baseline_sensors/`)
- **Modular Drivers:** Genuine DHT22 (GPIO 4 single-wire), BMP280 (I2C0 `0x76`), HC-SR04 (TRIG=5, ECHO=18), and LDR (ADC1_CH6 / GPIO 34) drivers built on `ESP-IDF v5.5.6` (`210,753 B` total image, `0` warnings).
- **Wokwi Validation [`Wokwi Simulation Validated`]:** `169.4 s` run verified live `DHT22` (`T` & `H`), `HC-SR04` (`45.5→403.5→30.3 cm`), `LDR` (`65–4000`), genuine `BMP280` I2C NACK → `ISOLATED` (`8.64 s`), and Stage 6 adaptive back-off/rapid-change with `heap=291,368 B`, `drops=0`, `cpu=0.4%–2.5%`. See [Wokwi_Real_Drivers_Validation_Guide.md](file:///d:/Projects/College/USOS/docs/testing/Wokwi_Real_Drivers_Validation_Guide.md).

---

## 3. Phase 4-2 Stage 6: Experimental Evaluation Methodology

To answer USOS's central engineering question quantitatively, an identical 4-sensor ESP32 application will be benchmarked in two configurations:
- **Baseline (Conventional):** Fixed 1 Hz sampling, manual error checks, no USOS middleware.
- **USOS-Integrated:** Same application logic with `#include <usos.h>` and `USOS_ADAPTER(...)`.

Python analysis scripts will compare:
1. **Integration Effort:** Application lines of code (LOC) modified, integration steps.
2. **Resource Overhead:** Static RAM, heap usage, Flash size (`idf.py size-components`), CPU % (`vTaskGetRunTimeStats`), task count (`PRF-001`–`PRF-003`).
3. **Reliability:** Fault detection latency (`PRF-004`), recovery time (`PRF-005`), recovery success rate, false-positive rate.
4. **Adaptation:** Reduction in sensor transactions, bus traffic, and CPU active time during stable vs. faulted periods (`PRF-006`).
5. **Scalability:** RAM and CPU growth from 1 to 5+ sensors.

### 2.6 Stage 7 — Telemetry & End-to-End Dashboard Validation
- **Host Unit Tests (`tests/unit/test_stage7.c`):** Bounded queue coalescing, critical event preservation under full-queue pressure, JSON bounds/NaN safety, monotonic sequence numbers, and MQTT disconnect/reconnect isolation.
- **Backend & C-to-WS E2E (`dashboard/backend/tests/test_backend.py`, `test_e2e_pipeline.py`):** MQTT payload schema validation, malformed rejection, `(device_id, seq)` deduplication, REST pagination/time-range filters, and live `/ws/live` broadcast from C-serialized payloads.
- **Frontend (`dashboard/frontend/src/App.test.tsx`):** Vitest + Testing Library verification of all 5 NOC views, live WebSocket updates, and disconnected/empty state handling.
- **Wokwi Live E2E & Benchmarks:** Validated via `examples/baseline_sensors` + `Wokwi-GUEST` + HiveMQ + PostgreSQL + FastAPI + React NOC (see [Stage7_Telemetry_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage7_Telemetry_Benchmark_Report.md)); **Physical Hardware Validation Pending**.

### 2.8 Stage 9 — Scalable Sensor Abstraction & Multi-Channel Validation
- **Host Unit Tests (`tests/unit/test_stage9.c`) [`Host Unit Tested`]:** Validate functional category & `USOS_BUS_1WIRE` strings, 2-channel `DHT22` (`T` + `H`) observation and per-channel out-of-range detection without double-counting `total_reads`, multi-instance isolation + duplicate ID rejection (`-3`), 7-channel mock `MPU6050` observation (`channel_count = 7 <= USOS_MAX_CHANNELS`), shared-bus port separation `(USOS_BUS_I2C, 0)` vs `(1)`, and `USOS_MAX_SENSORS = 16` + `channel_count > 8` (`-4`) bounds.
- **ESP-IDF `v5.5.6` Zero-Code Build (`examples/baseline_sensors/`):** Verify all bundled drivers compile inside `libUSOS.a` (`drivers/adapters/`, `drivers/esp32/`) with zero driver files in `examples/baseline_sensors/main/` and `0xe6220` B `.bin` output; **Physical Hardware Validation Pending** (see [Stage9_Abstraction_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage9_Abstraction_Report.md)).

### 2.9 Stage 10 — Platform Abstraction Layer & Identity Validation
- **Dependency Isolation Check (`scripts/check_platform_isolation.ps1`):** Scans `src/` and `include/` for forbidden `freertos/*`, `esp_*`, `driver/*`, `mqtt_client.h`, `nvs_flash.h`, and `lwip/*` includes; fails on any violation (`0` violations).
- **Host Unit Tests (`tests/unit/test_stage10.c`) [`Host Unit Tested`]:** Validate `usos_pal_platform_get_info()`, unknown/unspecified board reporting, classic ESP32 ADC2+Wi-Fi and SPI-flash pin validation, GPIO/ADC/I2C/SPI/UART/1-Wire PAL operations and error handling, RTOS static mutexes, WDT/reset mocks, interface-aware `usos_pal_bus_recover()` (`USOS_PAL_ERR_UNSUPPORTED` on GPIO/1-Wire), and telemetry PAL offline/online queue isolation.
- **ESP-IDF `v5.5.6` Build (`examples/baseline_sensors/`):** Verify `platform/common/` and `platform/esp32/*/` compile cleanly into `libUSOS.a` with runtime `esp_chip_info()` identity and zero application-side platform glue; **Physical Hardware Validation Pending** (see [Stage10_Platform_Abstraction_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage10_Platform_Abstraction_Report.md)).

### 2.10 Stage 11 — 15-Sensor Driver & Adapter Expansion Validation
- **Host Unit Tests (`tests/unit/test_stage11.c`) [`Host Unit Tested`]:** Verify all 15 `USOS_SENSOR_*` macros, `usos_sensor_type_t` strings, bus/channel descriptors, and bounded `16`-slot registration (`15/15` registered).
- **ESP-IDF `v5.5.6` Build (`examples/baseline_sensors/`):** Verify all 15 drivers in `drivers/esp32/*/` and `drivers/adapters/usos_builtin_adapters.c` compile cleanly into `libUSOS.a` (`0xe6e10` B `.bin`, `0` warnings); **Stage 12 Wokwi Verification & Physical Hardware Validation Pending** (see [Stage11_Driver_Expansion_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage11_Driver_Expansion_Report.md)).

### 2.11 Stage 12 — Individual Sensor Verification `[COMPLETE]`
- **Zero-Code Wokwi Examples (`examples/stage12_sensor_verification/*`):** `12` active standalone Wokwi examples verified (`BMP280` `UNSUPPORTED IN WOKWI`; `DS18B20` & `HX711` removed/deferred from Stage 12).
- **Build & Simulation Status:** **12/12** active Stage 12 sensors are **WOKWI VERIFIED** (`err=0`, captured logs in `docs/testing/stage12/*_log.txt`) via [Stage12_Manual_Wokwi_Verification_Guide.md](file:///d:/Projects/College/USOS/docs/testing/Stage12_Manual_Wokwi_Verification_Guide.md) (see [Stage12_Sensor_Verification_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage12_Sensor_Verification_Report.md)).

### 2.7 Phase 1 Extension — Stages 9–13 Scalability & Multi-Sensor Verification `[PLANNED]`
- **Stage 9/10 Host Unit Tests:** Multi-channel sample validation (`FLOAT`/`INT32`/`BOOL`), multiple instances of the same sensor model via Tier-2 `usos_adapter_read()`, platform/board capability rejection (e.g., ADC2 pin conflict when Wi-Fi enabled), and PAL isolation of `src/telemetry/`.
- **Stage 12 Individual Sensor Verification (Wokwi):** Per-sensor verification matrix covering initialization, normal reads, variation, invalid/out-of-range detection, interface-applicable comm/timeout faults, reinit/reset, adaptive bounds, health score, and telemetry. Native Wokwi parts (`wokwi-dht22`, `board-bmp180`, `wokwi-mpu6050`, `wokwi-hc-sr04`, `wokwi-pir-motion-sensor`, `wokwi-photoresistor-sensor`, `wokwi-gas-sensor`, `board-mfrc522`, `wokwi-ntc-temperature-sensor`, `wokwi-potentiometer`, `wokwi-analog-joystick`, `wokwi-pushbutton`) are **WOKWI VERIFIED**; `DS18B20` & `HX711` are deferred/removed from Stage 12; `BMP280` remains physical-hardware / custom-chip only.
- **Stage 13 Multi-Sensor & Scalability (`tests/unit/test_stage13.c` & `examples/stage13_scalability/*`) [`COMPLETE`]:** Configurations A–F (Environmental, Shared `I2C0` Bus, `ADC1` Analog, Digital/Pulse/SPI, Mixed-Interface Fault Isolation, and `16`-sensor scaling) are **Host Unit Tested** (`4 → 8 → 12 → 16` scaling + 16-sensor fault isolation, `11/11` CTest), **ESP-IDF Build Verified** (`6/6` configs), and **Wokwi Validated**; see [Stage13_Scalability_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage13_Scalability_Benchmark_Report.md). *(Physical hardware validation pending.)*
- **Stage 14 Zero-Code & External Component Acceptance Test (`[COMPLETE]`):** Verified `examples/stage14_zero_code_acceptance/` consuming `USOS` (`idf_component.yml`) via `EXTRA_COMPONENT_DIRS` / `REQUIRES USOS` with **only** `#include "usos.h"` and `USOS_ADAPTER(...)` (`0x3aea0` B `.bin`, `0` errors on ESP-IDF `v5.5.6`); see [Stage14_Phase1_Freeze_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage14_Phase1_Freeze_Report.md). *(Phase 1 Frozen; physical hardware validation pending for Phase 4-2.)*
