# USOS Development Roadmap

**Document Version:** 1.0.0  
**Status:** Frozen — Stage 1 Baseline  
**Primary Source of Truth:** [USOS Complete Project Design.md](file:///d:/Projects/College/USOS/USOS%20Complete%20Project%20Design.md)

---

## Overview

USOS is a **B.Tech 4th Year Major Project (ECE)** structured into two sequential phases across two semesters:
- **Phase 4-1 (4th Year, 1st Semester): USOS Core Reliability Middleware** — `[CORE / MANDATORY]`
- **Phase 4-2 (4th Year, 2nd Semester): Intelligent USOS** — Advanced reliability, analytics, experimental evaluation, and `[OPTIONAL]` intelligence.

Stages are ordered by technical dependency rather than arbitrary calendar deadlines.

```mermaid
flowchart LR
    subgraph P1["Phase 4-1: Core Reliability Middleware (Mandatory)"]
        S1["Stage 1: Architecture & Spec"] --> S2["Stage 2: Integration Layer"]
        S2 --> S3["Stage 3: Observation Engine"]
        S3 --> S4["Stage 4: Health & Fault Engine"]
        S4 --> S5["Stage 5: Recovery Engine"]
        S4 --> S6["Stage 6: Adaptive Engine"]
        S5 --> S7["Stage 7: Basic Telemetry & Dashboard"]
        S6 --> S7
    end

    subgraph P2["Phase 4-2: Intelligent USOS"]
        P2S1["Stage 1: Advanced Adaptive"] --> P2S2["Stage 2: Advanced Reliability"]
        P2S2 --> P2S3["Stage 3: Advanced Monitoring"]
        P2S3 --> P2S4["Stage 4: Optional Intelligence (TinyML)"]
        P2S3 --> P2S5["Stage 5: Advanced Dashboard"]
        P2S5 --> P2S6["Stage 6: Experimental Evaluation"]
    end

    S7 --> P2S1
```

---

## Phase 4-1: USOS Core Reliability Middleware `[CORE / MANDATORY]`

### Stage 1: Architecture and Specification `[FROZEN / COMPLETE]`
- **Objective:** Establish the complete engineering, architectural, and interface baseline before writing implementation code.
- **Tasks:**
  - Finalize `SRS.md`, `ARCHITECTURE.md`, `ROADMAP.md`, `API_Specification.md`, `Test_Strategy.md`, `STAGE_1_REVIEW.md`, and ADRs.
  - Resolve build framework choice (ESP-IDF with CMake) and `USOS_ADAPTER` interception strategy.
  - Define health, fault, recovery, adaptive (pass-through default), and telemetry data contracts.
- **Expected Deliverables:** Frozen documentation suite in root and `docs/`.
- **Dependencies:** None.
- **Validation Criteria:** Cross-document consistency check passed; all Stage 1 decisions signed off in `STAGE_1_REVIEW.md`.
- **Definition of Done:** All Stage 1 documents frozen with Stage 2 entry gates clearly defined.

### Stage 2: Integration Layer `[COMPLETE]`
- **Objective:** Prove ESP-IDF linker wrapping (`--wrap=app_main` and `usos_register_adapter(WRAP_SYMBOLS ...)`) and implement `usos.h`, `USOS_ADAPTER(...)`, PAL skeleton, and driver interception hooks so an existing application compiles and runs with minimal changes.
- **Tasks:**
  - **Build Proof Gate:** Validate `-Wl,--wrap=app_main` redirection and `usos_register_adapter(WRAP_SYMBOLS ...)` linker propagation to the final ESP-IDF executable (1 wrapped C function + 1 unwrapped function + runtime test).
  - Implement `usos.h` and `USOS_ADAPTER` declarative configuration structures (with `cache_enabled = false` pass-through default).
  - Implement Sensor Management Layer (static registry).
  - Implement FreeRTOS PAL (`usos_pal_rtos`) and ESP32 HAL PAL (`usos_pal_hw`) stubs.
  - Implement linker `--wrap` and/or wrapper shims for DHT22, BMP280, HC-SR04, and LDR.
- **Expected Deliverables:** `include/usos.h`, `src/integration/`, `src/registry/`, `platform/esp32_freertos/`, and a minimal example in `examples/`.
- **Dependencies:** Phase 4-1 Stage 1.
- **Validation Criteria:** Existing baseline sensor application compiles and runs on Wokwi/ESP32 with zero application logic rewrites (`INT-001`, `INT-003`).
- **Definition of Done:** Host unit tests for registry/adapter config pass; example firmware builds and boots cleanly.

### Stage 3: Observation Engine `[COMPLETE]`
- **Objective:** Capture sensor, hardware, FreeRTOS runtime, and USOS self-resource observations with minimal overhead.
- **Tasks:**
  - Implement Observation Engine event queue and `usos_task`.
  - Implement Sensor Monitor (value, latency, status, timeouts, missed samples).
  - Implement Hardware Monitor (I2C/SPI/UART error counters, GPIO/ADC status).
  - Implement Runtime Monitor (task states, CPU %, stack high-water mark, free heap, TWDT).
  - Implement USOS Resource Monitor (queue peak, USOS task CPU/stack, static RAM).
- **Expected Deliverables:** `src/observation/` modules and Wokwi observation demo.
- **Dependencies:** Phase 4-1 Stage 2.
- **Validation Criteria:** All four observation streams produce accurate timestamped events under normal and fault-injected runs.
- **Definition of Done:** Unit tests pass on host; Wokwi run prints accurate sensor + FreeRTOS runtime metrics.

### Stage 4: Health and Fault Engine `[COMPLETE]`
- **Objective:** Convert raw observations into deterministic health states/scores and classified fault events.
- **Tasks:**
  - Implement Health Assessment Engine (`HEALTHY`, `DEGRADED`, `FAULT`, `RECOVERY`, `0–100` score + factor breakdown, hysteresis).
  - Implement Fault Detection Engine (comm failure, timeout, invalid/out-of-range/stuck value, bus error, stack/heap pressure, task starvation).
  - Implement bounded Fault History Ring Buffer.
- **Expected Deliverables:** `src/reliability/` modules and Unity unit test suite.
- **Dependencies:** Phase 4-1 Stage 3.
- **Validation Criteria:** Injected faults (NACK, disconnect, NaN, out-of-range, low heap) deterministically trigger expected fault classes and health transitions without flapping.
- **Definition of Done:** 100% pass on host unit tests for all fault classes and health hysteresis rules.
- **Verification Status:** Implementation complete; **Host Unit Tested** (`tests/unit/test_stage4.c`, 100% pass); **Wokwi Simulation Validated** (`examples/stage4_fault_injection/` + `examples/baseline_sensors/`); **Physical Hardware Validation Pending**.

### Stage 5: Recovery Engine `[COMPLETE]`
- **Objective:** Execute bounded, tiered self-healing actions and post-recovery verification.
- **Tasks:**
  - Implement Recovery State Machine (`RETRY → REINIT_DRIVER → RESET_HW → TASK_RESTART (opt-in) → ISOLATED`).
  - Enforce `max_retries`, `cooldown_ms`, and sliding-window recovery budgets.
  - Implement post-recovery verification and safe-fallback/isolation notifications.
- **Expected Deliverables:** `src/recovery/` module and fault-recovery Wokwi + hardware test scenarios.
- **Dependencies:** Phase 4-1 Stage 4.
- **Validation Criteria:** Recoverable faults (transient I2C NACK, sensor timeout) recover and return to `HEALTHY`; permanent faults (disconnected sensor) hit retry limit and transition cleanly to `ISOLATED` without infinite loops.
- **Definition of Done:** Unit tests and Wokwi fault-injection tests verify bounded recovery for all supported fault classes.
- **Verification Status:** Implementation complete; **Host Unit Tested** (`tests/unit/test_stage5.c`, 100% pass); **ESP-IDF Built & Wokwi-Ready** (`examples/stage5_fault_injection/`, Wokwi runtime execution pending user VS Code run); **Physical Hardware Validation Pending**.

### Stage 6: Adaptive Engine `[COMPLETE]`
- **Objective:** Dynamically adjust monitoring and sampling rates within adapter constraints to balance observability and resource overhead.
- **Tasks:**
  - Implement Adaptive Sampling Engine policy (rate-of-change, health state, fault history, CPU/heap pressure).
  - Enforce `min_rate_ms`, `max_rate_ms`, `required_rate_ms`, and `adaptive_allowed` boundaries.
  - Integrate adaptive cache/interval control into Integration wrappers and Observation scheduling.
- **Expected Deliverables:** `src/adaptive/` module and adaptation trace tests.
- **Dependencies:** Phase 4-1 Stage 4.
- **Validation Criteria:** Sampling/monitoring interval increases toward `max_rate_ms` during stable operation, decreases toward `min_rate_ms` during rapid change/degraded health, enters diagnostic sampling mode on suspected fault, and never violates `adaptive_allowed == false` (`required_rate_ms`).
- **Definition of Done:** Unit tests and Wokwi runs demonstrate measurable transaction reduction in stable state and diagnostic step-up during faults.
- **Verification Status:** Implementation complete; **Host Unit Tested** (`tests/unit/test_stage6.c`, 100% pass); **ESP-IDF Build Verified** (`examples/stage6_adaptive/`); **Wokwi Simulation Validated** (`51.1 s` initial + `53.5 s` corrected runs: Scenarios A–D, `77.1%` DHT/LDR & `44.8%`–`80.2%` BMP tx reduction, `1000 ms` fixed-rate); **Physical Hardware Validation Pending**.

### Stage 7: Basic Telemetry and Dashboard `[COMPLETE]`
- **Objective:** Provide end-to-end visibility from ESP32 to the React dashboard while preserving autonomous local operation.
- **Tasks:**
  - Implement Telemetry Engine (bounded queue, JSON batching, MQTT client with non-blocking backpressure).
  - Implement FastAPI MQTT subscriber, PostgreSQL schema, and REST/WebSocket API.
  - Implement React + Vite dashboard (System Overview, Sensor Monitoring, Runtime Monitoring, Fault/Recovery & Adaptive views).
  - Measure baseline Phase 4-1 performance metrics (`PRF-001`–`PRF-006`).
- **Expected Deliverables:** `src/telemetry/`, `dashboard/backend/`, `dashboard/frontend/`, and initial benchmark report (`docs/testing/Stage7_Telemetry_Benchmark_Report.md`).
- **Dependencies:** Phase 4-1 Stages 5 and 6.
- **Validation Criteria:** Live ESP32 telemetry renders on React UI; disconnecting MQTT/Wi-Fi does not interrupt local USOS recovery.
- **Definition of Done:** End-to-end Phase 4-1 acceptance criteria (`SRS.md` Section 25) verified.
- **Verification Status:** Implementation complete; **Host Unit Tested** (`test_stage7.c`, `test_backend.py`, `test_e2e_pipeline.py`, `App.test.tsx`); **ESP-IDF Build Verified** (`baseline_sensors` + `conventional_baseline`); **Wokwi Simulation Validated** (`138.8 s` live run via `Wokwi-GUEST` → `broker.hivemq.com` → FastAPI → PostgreSQL → React NOC); **Physical Hardware Validation Pending**.

### Stage 8: Final Integration & Developer Experience Refactoring `[COMPLETE]`
- **Objective:** Eliminate manual `__wrap_*`, `__real_*`, and trampoline boilerplate from user applications so integration requires **only** `#include "usos.h"` and `USOS_ADAPTER(...)`.
- **Tasks:**
  - Automate or internalize wrapper and trampoline generation inside USOS / CMake build helpers (`usos_register_adapter()`).
  - Preserve existing application-facing APIs and Stage 2–7 core reliability behavior.
  - Refactor reference examples to demonstrate pure two-element integration (`#include "usos.h"` + `USOS_ADAPTER(...)`).
- **Expected Deliverables:** Updated `cmake/usos_cmake_helpers.cmake`, zero-boilerplate reference examples, `tests/unit/test_stage8.c`, and `docs/testing/Stage8_Integration_Report.md`.
- **Dependencies:** Phase 4-1 Stage 7.
- **Validation Criteria:** Host unit tests (`Host Unit Tested`) and Wokwi simulations (`Wokwi Simulation Validated`) pass with zero manual wrapper/trampoline code in `main.c`.
- **Definition of Done:** Application integration requires only `#include "usos.h"` and `USOS_ADAPTER(...)`; `Physical Hardware Validation Pending` until hardware bench testing.
- **Verification Status:** Implementation complete; **Host Unit Tested** (`tests/unit/test_stage8.c`, `7/7` CTest suites pass); **ESP-IDF Build Verified** (`examples/baseline_sensors` builds `0xe5800` B `.bin` with `__wrap_*` symbols verified in ELF); **Wokwi Simulation Validated** (`60.6 s` run with zero-boilerplate `baseline_sensors`, live readings/faults/recovery/adaptive reflected on dashboard); **Physical Hardware Validation Pending**.

### Stage 9: Scalable Sensor Abstraction and Multi-Channel Data Model `[COMPLETE]`
- **Objective:** Establish the generic sensor architecture and **USOS-owned driver/adapter model** (`drivers/interfaces/`, `drivers/adapters/`, `drivers/esp32/`) so multiple sensor instances and multi-channel observations work with zero driver files in `examples/*` (`ADR-003`).
- **Tasks:**
  - Add functional categories, capability bitmasks, `USOS_BUS_1WIRE`, and `USOS_MAX_CHANNELS = 8` (`usos_sensor_sample_t`).
  - Add Tier-2 instance-based dispatch (`usos_adapter_read`) and internal driver auto-binding (`init_fn`, `read_fn`, `reinit_fn`, `hw_reset_fn` inside `USOS_SENSOR_*` macros) alongside Tier-1 `--wrap`; expand `USOS_MAX_SENSORS` default to `16` + per-`(bus_type, bus_port)` bus stats.
  - Establish `drivers/` inside the USOS component so applications never own or copy sensor drivers.
- **Expected Deliverables:** Updated `include/usos_types.h`, `src/registry/`, `src/integration/`, `src/observation/`, `drivers/` scaffold, `ADR-003`, and Stage 9 host unit tests.
- **Dependencies:** Phase 4-1 Stage 8.
- **Validation Criteria:** Multiple instances of the same sensor and multi-channel sensors (`DHT22` T+H, `MPU6050`) register, initialize, sample, and fault-check independently with zero core engine model conditionals and zero driver files in application code.
- **Verification Status:** Implementation complete; **Host Unit Tested** (`tests/unit/test_stage9.c`, `8/8` CTest suites pass under `-std=c11 -Wall -Wextra -Werror`); **ESP-IDF Build Verified** (`examples/baseline_sensors` builds `0xe6220` B `.bin` with USOS-owned `drivers/` compiled inside `libUSOS.a` and zero local driver files in `examples/baseline_sensors/main/`); **Physical Hardware Validation Pending**.

### Stage 10: Platform Abstraction Layer and ESP32 Platform Identity `[COMPLETE]`
- **Objective:** Establish complete internal platform driver ownership inside `platform/{common,esp32,mock}/`, ESP32 platform identification, and capability discovery so applications require zero platform-specific USOS code (`ADR-004`).
- **Tasks:**
  - Implement `usos_pal_platform.h` (`usos_platform_info_t`, `CONFIG_USOS_BOARD_*`, runtime `esp_chip_info()`, capability bitmask).
  - Implement ESP32 GPIO, ADC, I2C, SPI, UART, 1-Wire, timing, memory, RTOS, reset/WDT (`usos_pal_bus_recover()`, `usos_pal_wdt_status()`), and `usos_pal_telemetry.h` inside `platform/esp32/`, removing all `freertos/*` and `esp_*` headers from `src/telemetry/`.
- **Expected Deliverables:** `platform/common/`, `platform/esp32/`, `platform/mock/`, `include/usos_pal_platform.h`, `include/usos_pal_telemetry.h`, `ADR-004`, and Stage 10 host tests.
- **Dependencies:** Phase 4-1 Stage 9.
- **Validation Criteria:** `src/` compiles with zero direct FreeRTOS/ESP-IDF includes; ESP32 MCU & board capabilities are reported and validated; applications supply zero platform glue.
- **Verification Status:** Implementation complete; **Dependency Isolation Verified** (`scripts/check_platform_isolation.ps1`: `0` forbidden includes in `src/` and `include/`); **Host Unit Tested** (`tests/unit/test_stage10.c`, `9/9` CTest suites pass under `-std=c11 -Wall -Wextra -Werror`); **ESP-IDF Build Verified** (`examples/baseline_sensors` builds `0xe6cc0` B `.bin` on ESP-IDF `v5.5.6`); **Physical Hardware Validation Pending**.

### Stage 11: Sensor Driver and Adapter Expansion `[COMPLETE]`
- **Objective:** Migrate existing drivers (`DHT22`, `BMP280`, `HC-SR04`, `LDR`) and implement prioritized Wokwi-supported drivers **inside the USOS library** (`drivers/esp32/` + `drivers/adapters/`), never inside `examples/*`.
- **Tasks:** Implement and bind `DS18B20`, `BMP180` (separate from `BMP280`), `PIR HC-SR501`, `MQ-2`, `HX711`, `MFRC522`, `MPU6050`, `NTC Thermistor`, `Potentiometer`, `Analog Joystick`, and `Pushbutton` inside `drivers/`.
- **Expected Deliverables:** Bundled drivers & adapters in `drivers/esp32/` and `drivers/adapters/` wired into root `CMakeLists.txt`.
- **Dependencies:** Phase 4-1 Stages 9 and 10.
- **Validation Criteria:** Every bundled driver compiles cleanly inside the `USOS` component on ESP-IDF `v5.5.6` and integrates declaratively via `USOS_ADAPTER(...)` without core engine changes.
- **Verification Status:** Implementation complete (`15/15` drivers + adapters); **Host Unit Tested** (`tests/unit/test_stage11.c`, `10/10` CTest suites pass under `-std=c11 -Wall -Wextra -Werror`); **ESP-IDF Build Verified** (`examples/baseline_sensors` builds `0xe6e10` B `.bin` with all 15 drivers in `libUSOS.a`); **Stage 12 Wokwi Verification & Physical Hardware Validation Pending**.

### Stage 12: Individual Sensor Verification `[COMPLETE — 12/12 Wokwi Verified]`
- **Objective:** Verify each bundled USOS driver individually in Wokwi via thin zero-code demonstration apps that only configure and consume USOS.
- **Expected Deliverables:** Per-sensor Wokwi verification configs (`examples/stage12_sensor_verification/*`), `Stage12_Manual_Wokwi_Verification_Guide.md`, and `Stage12_Sensor_Verification_Report.md`.
- **Dependencies:** Phase 4-1 Stage 11.
- **Validation Criteria:** All Wokwi-supported bundled sensors pass interface-appropriate reliability tests with zero driver code in `examples/` (`BMP280` documented as requiring custom chip / physical hardware; `DS18B20` & `HX711` deferred/removed from Stage 12).
- **Verification Status:** `12/12` active zero-code Wokwi examples verified with `err=0` and live input tracking (`docs/testing/stage12/*_log.txt`); `10/10` CTest suites pass; `BMP280` `UNSUPPORTED IN WOKWI`; `DS18B20` & `HX711` removed/deferred. **Physical Hardware Validation Pending.**

### Stage 13: Multi-Sensor Integration and Scalability Testing `[COMPLETE]`
- **Objective:** Validate coexistence of multiple bundled drivers and sensor instances, shared-bus operation, fault isolation, and scaling across 4, 8, 12, and 16 sensors in Wokwi with zero manual USOS driver/integration code in `main.c`.
- **Tasks:** Run Configurations A–F (Environmental, I2C shared-bus, Analog, Digital/Pulse, Mixed Interface, and 4→8→12→16 scalability) and measure CPU, RAM, Flash, heap, queue peak, and latencies.
- **Expected Deliverables:** Zero-code multi-sensor Wokwi configs (`examples/stage13_scalability/*`) and [Stage13_Scalability_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage13_Scalability_Benchmark_Report.md).
- **Dependencies:** Phase 4-1 Stage 12.
- **Validation Criteria:** Shared-bus and 16-sensor configurations run stably; single-sensor faults isolate without crashing unrelated sensors; `main.c` contains only `#include "usos.h"` + `USOS_ADAPTER(...)` + app logic.
- **Verification Status:** **COMPLETE** — `tests/unit/test_stage13.c` (`4/8/12/16` scaling + 16-sensor fault isolation, `11/11` CTest suites) passed; `6/6` zero-code ESP-IDF `v5.5.6` Wokwi configurations (`config_a`–`config_f`, including `ldr_driver` `ADC1` PAL sharing & `bmp280_driver` `I2C0` PAL sharing fixes) built and validated in Wokwi. **Physical Hardware Validation Pending.**

### Stage 14: Documentation, Packaging and Phase 1 Freeze `[COMPLETE — PHASE 1 FROZEN]`
- **Objective:** Package USOS as a self-contained reusable ESP-IDF component (consumable by external projects without copying internal driver files), verify a concrete **Zero-Code Acceptance Test** (`#include "usos.h"` + `USOS_ADAPTER(...)` with empty/business-only `app_main()`), and freeze Phase 1 (Stages 1–14) documentation.
- **Expected Deliverables:** Reusable `USOS` component packaging ([idf_component.yml](file:///d:/Projects/College/USOS/idf_component.yml)), external-app zero-code acceptance test (`examples/stage14_zero_code_acceptance/`), [Stage14_Phase1_Freeze_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage14_Phase1_Freeze_Report.md), and synchronized `ARCHITECTURE.md`, `SRS.md`, `ROADMAP.md`, `README.md`, `CHANGELOG.md`, and `Test_Strategy.md`.
- **Dependencies:** Phase 4-1 Stage 13.
- **Validation Criteria:** External ESP-IDF app consumes `USOS` with zero copied driver/platform files and zero manual sensor-reading calls; `Physical Hardware Validation Pending` clearly tracked for Phase 2.
- **Verification Status:** **COMPLETE** — `idf_component.yml` added, `examples/stage14_zero_code_acceptance` built cleanly on ESP-IDF `v5.5.6` (`0x3aea0` B `.bin`, `77%` free), `scripts/check_platform_isolation.ps1` passed (`0` violations), and `11/11` CTest suites passed. **ZIP Distribution (`dist/USOS-v1.0.0.zip`)** independently validated via external `USOS_External_Validation/` (`0x3aef0` B `.bin`, see [USOS_Distribution_Validation_Report.md](file:///d:/Projects/College/USOS/docs/testing/USOS_Distribution_Validation_Report.md)). **Phase 4-1 Frozen; Physical Hardware Validation Pending for Phase 4-2.**

---

## Phase 4-2: Intelligent USOS & Physical Hardware (Phase 2)

### Stage 1: Advanced Adaptive Management `[MANDATORY]`
- **Objective:** Refine adaptive policies with sensor prioritization, resource-aware throttling, and adaptive diagnostic scheduling.
- **Tasks:** Priority-weighted throttling under CPU/RAM pressure; hysteresis tuning for rate transitions.
- **Expected Deliverables:** Updated `src/adaptive/` policies and unit tests.
- **Dependencies:** Phase 4-1 Stage 7.
- **Validation Criteria:** High-priority sensors retain target rates while low-priority sensors throttle under simulated CPU load.
- **Definition of Done:** Policy tests pass and show improved CPU stability under load.

### Stage 2: Advanced Reliability `[MANDATORY]`
- **Objective:** Add degradation trend detection, component reliability scoring, and cross-component fault correlation.
- **Tasks:** Implement bus-level correlation (e.g., multiple I2C sensors failing → I2C bus fault) and sliding-window degradation scoring.
- **Expected Deliverables:** Enhanced `src/reliability/` correlation & trend modules.
- **Dependencies:** Phase 4-2 Stage 1.
- **Validation Criteria:** Simulated shared-bus failure is attributed to the bus rather than isolating each sensor independently.
- **Definition of Done:** Correlation unit & Wokwi tests pass.

### Stage 3: Advanced Monitoring `[MANDATORY]`
- **Objective:** Enable long-term reliability metrics, runtime trend analysis, and fault clustering in the backend.
- **Tasks:** PostgreSQL aggregation queries and FastAPI endpoints for historical health/fault/resource trends.
- **Expected Deliverables:** Backend analytics endpoints and database migrations.
- **Dependencies:** Phase 4-2 Stage 2.
- **Validation Criteria:** Historical queries return accurate MTBF/recovery-rate metrics over multi-hour test runs.
- **Definition of Done:** Backend integration tests pass.

### Stage 4: Optional Intelligence `[OPTIONAL / RESEARCH]`
- **Objective:** Evaluate lightweight ML/statistical extensions *only* after core USOS is stable.
- **Tasks:** Prototype TinyML (TensorFlow Lite Micro / scikit-learn exported model) anomaly detection or sensor fusion on ESP32.
- **Expected Deliverables:** Optional compile-time flag `USOS_ENABLE_TINYML` and overhead comparison.
- **Dependencies:** Phase 4-2 Stage 3.
- **Validation Criteria:** Core USOS remains 100% functional with feature disabled; overhead of optional ML is quantified.
- **Definition of Done:** Feature is cleanly isolated behind compile-time flag; core project remains complete regardless of inclusion.

### Stage 5: Advanced Dashboard `[MANDATORY]`
- **Objective:** Expose historical analytics, recovery success rates, adaptation reasons, and estimated resource savings in the UI.
- **Tasks:** Add trend charts (Recharts/Chart.js) and comparative resource-savings panels to React dashboard.
- **Expected Deliverables:** Updated `dashboard/frontend/` views.
- **Dependencies:** Phase 4-2 Stage 3.
- **Validation Criteria:** All Phase 4-2 Stage 5 dashboard views render live and historical data accurately.
- **Definition of Done:** UI verification checklist passes.

### Stage 6: Experimental Evaluation `[MANDATORY / RESEARCH]`
- **Objective:** Quantitatively evaluate USOS against a Conventional Fixed-Rate Embedded System.
- **Tasks:**
  - Build identical sensor application in two variants: Conventional vs. USOS-integrated.
  - Execute Python benchmarking & analysis scripts across: Integration effort (LOC changed), Resource overhead (RAM, Flash, CPU), Reliability (detection latency, recovery time, success rate, false positives), Adaptation (sampling/CPU/comm savings), and Scalability (1 to N sensors).
- **Expected Deliverables:** Evaluation dataset, Python analysis scripts, and final benchmark report populating all `TBD` targets in `SRS.md`.
- **Dependencies:** Phase 4-2 Stage 5.
- **Validation Criteria:** Reproducible benchmark runs comparing Conventional vs. USOS on physical ESP32 hardware.
- **Definition of Done:** Complete empirical results documented with clear trade-off analysis.
