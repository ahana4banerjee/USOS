# USOS — Universal Sensor Operating System

**Lightweight Embedded Reliability Middleware for Adaptive Sensor, Hardware, and Runtime Management**

> **Academic Context & Status:** This is my **B.Tech 4th Year Major Project** in **Electronics and Communication Engineering (ECE)**, structured across two semesters in two phases:
> - **Phase 4-1 (4th Year, 1st Semester):** USOS Core Reliability Middleware *(Current — Stages 1–6 Complete; Stage 7 Basic Telemetry & Dashboard Next)*
> - **Phase 4-2 (4th Year, 2nd Semester):** Intelligent USOS & Experimental Evaluation
>
> *Validation Policy: Current stages are validated via **Host Unit Tests** and **Wokwi ESP32 Simulation**. **Physical Hardware Validation is Pending** until ESP32 boards and physical sensors are arranged.*

---

## Overview

**USOS (Universal Sensor Operating System)** is a lightweight reliability middleware and monitoring framework designed to run underneath existing FreeRTOS embedded applications. It is **not** a replacement for an RTOS—instead, it adds an autonomous reliability layer that observes sensors, hardware buses, and FreeRTOS runtime health, detects faults, adapts sampling/monitoring rates, executes bounded self-healing, and streams telemetry to an external dashboard.

The central design philosophy is **minimal developer integration**:

> **USOS should improve the reliability and observability of an existing embedded system without requiring developers to rewrite their application.**

---

## Problem Being Addressed

As embedded applications grow in sensor count and RTOS task complexity, reliability code—communication retries, sensor resets, stack/heap checks, watchdogs, and remote logging—becomes fragmented and tightly coupled to business logic. At the same time, fixed sampling and monitoring rates waste CPU, bus bandwidth, and power when the system is stable, while failing to increase diagnostic visibility during faults.

---

## Proposed Solution

USOS introduces a modular C/C++ middleware layer executing a continuous **Observe → Assess → Decide → Act → Report** loop beneath unmodified application logic:

```mermaid
flowchart LR
    APP["Existing Application<br/>(Unchanged Logic)"] --> INT["USOS Integration Layer<br/>(USOS_ADAPTER)"]
    INT --> OBS["Observe<br/>(Sensors, HW, RTOS, Resources)"]
    OBS --> REL["Assess<br/>(Health Score & Fault Detection)"]
    REL --> ADP["Adapt<br/>(Dynamic Sampling & Monitoring)"]
    REL --> REC["Heal<br/>(Bounded Recovery & Isolation)"]
    REL --> TEL["Report<br/>(MQTT → FastAPI → PostgreSQL → React)"]
```

---

## Key Planned Features

- **Minimal Declarative Integration:** Single `#include <usos.h>` and `USOS_ADAPTER(...)` configuration without scattering `USOS_*` calls across application code.
- **Multi-Domain Observation:** Monitors sensor readings/latency, I2C/SPI/UART/GPIO hardware status, FreeRTOS task/stack/heap/CPU metrics, and USOS's own resource overhead.
- **Transparent Health Scoring:** Discrete states (`HEALTHY`, `DEGRADED`, `FAULT`, `RECOVERY`) backed by a `0–100` score and per-factor breakdown.
- **Bounded Self-Healing:** Tiered recovery (retry → driver reinit → sensor/peripheral reset → safe task restart → isolation) with strict retry limits and cooldowns.
- **Constraint-Safe Adaptive Sampling:** Dynamically scales sampling/monitoring within developer-defined `min_rate`, `max_rate`, and `required_rate` bounds.
- **Autonomous Local Operation:** Continues full local monitoring and recovery even when MQTT/dashboard connectivity is unavailable.
- **Full-Stack Observability:** Real-time and historical dashboard built with MQTT, FastAPI, PostgreSQL, and React + Vite.

---

## Technology Stack

| Layer | Technology |
| :--- | :--- |
| **Embedded MCU & RTOS** | ESP32, FreeRTOS, C/C++ |
| **Build & Simulation** | ESP-IDF (CMake), Wokwi |
| **Initial Sensors** | DHT22, BMP280, HC-SR04, LDR (ADC), MPU6050 (optional) |
| **Buses & Interfaces** | I2C, SPI, UART, GPIO, ADC |
| **Telemetry & Backend** | MQTT, FastAPI, PostgreSQL |
| **Frontend Dashboard** | React, Vite, Recharts / Chart.js |
| **Testing & Analysis** | Unity / CMock, Python (benchmarking) |

---

## Hardware & Software Requirements

- **Hardware (Target):** ESP32 development board, DHT22, BMP280, HC-SR04, LDR + resistor, optional MPU6050.
- **Simulation:** Wokwi ESP32 simulator for pre-hardware validation.
- **Software:** ESP-IDF toolchain with CMake (approved in [ADR-001](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md)), Python 3.10+, PostgreSQL, Node.js (for React/Vite dashboard), and an MQTT broker (e.g., Mosquitto).

---

## Repository Structure

```text
USOS/
├── USOS Complete Project Design.md   # Primary project concept & design baseline
├── SRS.md                            # Software Requirements Specification
├── Architecture.md                   # System & Software Architecture Specification
├── Roadmap.md                        # Milestone-based Development Roadmap
├── CONTRIBUTING.md                   # Contribution & engineering guidelines
├── .gitignore                        # Ignore rules (ESP-IDF, C++, Python, Node)
├── include/                          # Public headers (usos.h, USOS_ADAPTER, PAL, reliability)
├── src/
│   ├── integration/                  # --wrap=app_main startup & driver wrapper dispatch
│   ├── registry/                     # Platform-independent static sensor registry
│   ├── observation/                  # Stage 3: Sensor, HW, Runtime & Resource monitors
│   ├── reliability/                  # Stage 4: Health Engine, Fault Detector & Fault History
│   ├── recovery/                     # Stage 5: Bounded Tiered Recovery & Verification Engine
│   └── adaptive/                     # Stage 6: Adaptive Sampling Policy, State Machine & Trace
├── platform/                         # FreeRTOS/ESP32 PAL & host mock PAL
├── examples/                         # wrap_proof, conventional_baseline, baseline_sensors, stage4/stage5/stage6
├── tests/unit/                       # Host unit tests (test_stage2..test_stage6)
├── dashboard/                        # FastAPI backend & React + Vite frontend [Pending Stage 7]
└── docs/
    ├── architecture/                 # Architecture Decision Records (ADRs)
    ├── design/                       # API & protocol specifications
    └── testing/                      # Test & evaluation strategy
```

---

## Development Status & Roadmap

USOS has completed **Phase 4-1 Stages 1–6** (Specification, Integration Layer, Observation Engine, Health & Fault Engine, Recovery Engine, and Adaptive Sampling Engine). **Stage 7 (Telemetry & Dashboard)** and **Stage 8 (Final Integration & Developer Experience Refactoring)** are upcoming.

- **Phase 4-1 (4th Year, 1st Semester) — USOS Core Reliability Middleware:** Architecture → Integration Layer → Observation Engine → Health & Fault Engine → Recovery Engine → Adaptive Engine → Basic Telemetry & Dashboard → Final Integration Refactoring.
- **Phase 4-2 (4th Year, 2nd Semester) — Intelligent USOS:** Advanced Adaptive Management → Advanced Reliability → Advanced Monitoring → Optional Intelligence (TinyML/Fusion) → Advanced Dashboard → Experimental Evaluation (Conventional vs. USOS).

See [Roadmap.md](file:///d:/Projects/College/USOS/Roadmap.md) for detailed stage deliverables, dependencies, and definitions of done.

---

# Development Progress and Stage-wise Validation

### Table A: Stage 3 vs Stage 4 Feature Comparison

| Capability | Stage 3 — Observation Engine | Stage 4 — Health and Fault Engine |
|---|---|---|
| **Sensor observation** | Tracks `total_reads`, `success_reads`, `error_reads`, `timeout_count`, `consecutive_errors`, `last_value`, `rate_of_change` | Reuses Stage 3 `usos_sensor_stats_t` directly via `usos_observation_get_sensor()` |
| **Communication monitoring** | Per-sensor error/timeout counters + per-bus (`GPIO`, `I2C`, `SPI`, `UART`, `ADC`) tx, NACK/timeout, and `available` flag | Classifies `COMM_FAILURE`, `BUS_NACK`, and `BUS_UNAVAILABLE` with active-fault deduplication |
| **Sample validity monitoring** | Counts `nan_count`, `out_of_range_count`, `stuck_count`, plus decaying `recent_nan_count` / `recent_oor_count` | Classifies `NAN_VALUE`, `OUT_OF_RANGE`, `STUCK_VALUE`; computes `validity_score` (`0–100`) |
| **Latency / freshness monitoring** | Tracks `min`/`max`/`avg_latency_us` (EMA) and `missed_samples` (`> 2x` interval) | Classifies `EXCESSIVE_LATENCY` and `MISSED_SAMPLES`; computes `latency_score` and `freshness_score` |
| **Health scoring** | Not implemented (registry initialized to static `100`) | Deterministic `0–100` weighted integer score across 6 factors (`comm`, `val`, `lat`, `fresh`, `rt`, `mem`) |
| **Health states** | Static `HEALTHY` placeholder | Active state machine: `HEALTHY`, `DEGRADED`, `FAULT`, `RECOVERY` (with Stage 5 recovery hooks) |
| **Fault classification** | Not implemented | 13 deterministic fault classes across sensor, bus, runtime, heap, stack, and watchdog domains |
| **Fault history** | Not implemented | Static `32`-entry circular ring buffer (`usos_fault_history.c`) with chronological retrieval & overwrite counter |
| **Hysteresis** | Not implemented | `80`/`85` score hysteresis band + consecutive bad/good streak counters (`2`/`3`/`3`) |
| **System-level health assessment** | Logs raw runtime/resource metrics only | Aggregates per-component health + runtime/memory scores (`usos_system_health_t`) with worst-component escalation |

### Table B: Resource Overhead Comparison (Stage 3 vs Stage 4 vs Stage 5)

*Measured on ESP32 (`ESP-IDF v5.5.6`, `sdkconfig.defaults` with FreeRTOS trace + runtime stats, `CONFIG_USOS_MAX_TRACKED_TASKS=24`, `CONFIG_USOS_OBS_QUEUE_LEN=16`) comparing `examples/baseline_sensors` against `examples/conventional_baseline` (`13,436 B` DRAM, `99,406 B` Flash, `53,723 B` IRAM, `5` tasks, `302,784 B` free heap).*

| Metric | Stage 3 (`baseline_sensors`) | Stage 4 (`baseline_sensors`) | Stage 5 (`baseline_sensors`) | Stage 4 → Stage 5 Change |
|---|---:|---:|---:|---:|
| **Static DRAM (`.data` + `.bss`)** | 19,980 B *(+6,544 B)* | 20,892 B *(+7,456 B)* | 22,140 B *(+8,704 B vs. conv.)* | **+1,248 B** |
| **Flash usage (`.text` + `.rodata` + `.appdesc`)** | 103,746 B *(+4,340 B)* | 107,918 B *(+8,512 B)* | 110,930 B *(+11,524 B vs. conv.)* | **+3,012 B** |
| **IRAM usage** | 54,051 B *(+328 B)* | 54,051 B *(+328 B)* | 54,051 B *(+328 B vs. conv.)* | **0 B** |
| **USOS static RAM (`libUSOS.a` `.bss` + `.data`)** | 7,411 B | 8,313 B | 9,562 B | **+1,249 B** |
| **Free heap (Wokwi steady-state)** | 296,240 B | 295,328 B | *Pending Wokwi run* | — |
| **CPU utilization (Wokwi 1s delta, 2-core)** | 0.4% | 0.5% | *Pending Wokwi run* | — |
| **FreeRTOS task count (Wokwi)** | 6 | 6 | *Pending Wokwi run* | — |
| **Observation queue drops (Wokwi)** | 0 | 0 | *Pending Wokwi run* | — |

### Table C: Stage-wise Implementation and Validation Status

| Stage | Module | Implementation Status | Host Testing | Wokwi Validation | Physical Hardware |
|---|---|---|---|---|---|
| **Phase 4-1 Stage 1** | Architecture & Specification | Complete (Frozen) | N/A | N/A | N/A |
| **Phase 4-1 Stage 2** | Integration Layer & PAL | Complete | `Host Unit Tested` (`test_stage2.c`) | `Wokwi Simulation Validated` | `Physical Hardware Validation Pending` |
| **Phase 4-1 Stage 3** | Observation Engine | Complete | `Host Unit Tested` (`test_stage3.c`) | `Wokwi Simulation Validated` | `Physical Hardware Validation Pending` |
| **Phase 4-1 Stage 4** | Health & Fault Engine | Complete | `Host Unit Tested` (`test_stage4.c`) | `Wokwi Simulation Validated` | `Physical Hardware Validation Pending` |
| **Phase 4-1 Stage 5** | Recovery / Self-Healing Engine | Complete | `Host Unit Tested` (`test_stage5.c`) | `Wokwi Simulation Validated` (`stage5_fault_injection`) | `Physical Hardware Validation Pending` |
| **Phase 4-1 Stage 6** | Adaptive Sampling Engine | Complete | `Host Unit Tested` (`test_stage6.c`) | `Wokwi Simulation Validated` (`stage6_adaptive`: `77.1%` DHT/LDR & `44.8%` BMP fault-run tx reduction, `80.2%` BMP baseline, `293,604 B` heap) | `Physical Hardware Validation Pending` |
| **Phase 4-1 Stage 7** | Basic Telemetry & Dashboard | Complete | `Host Unit Tested` (`test_stage7.c`, `test_backend.py`, `test_e2e_pipeline.py`, `App.test.tsx`) | `Wokwi Simulation Validated` (`baseline_sensors` + HiveMQ + PostgreSQL + FastAPI + React NOC) | `Physical Hardware Validation Pending` |
| **Phase 4-1 Stage 8** | Final Integration & DX Refactoring | Complete | `Host Unit Tested` (`test_stage8.c` + CMake gen) | `Wokwi Simulation Validated` (`60.6 s` zero-boilerplate `baseline_sensors` + live dashboard) | `Physical Hardware Validation Pending` |
| **Phase 4-2 Stages 1–6** | Intelligent USOS & Evaluation | `PLANNED` | Pending | Pending | `Physical Hardware Validation Pending` |

### Table D: Stage 4 Fault Injection Coverage

| Coverage Category | Fault Classes | Evidence Source |
|---|---|---|
| **Verified in Host Unit Tests (`Host Unit Tested`)** | `TIMEOUT`, `COMM_FAILURE`, `BUS_NACK`, `BUS_UNAVAILABLE`, `NAN_VALUE`, `OUT_OF_RANGE`, `STUCK_VALUE`, `MISSED_SAMPLES`, `EXCESSIVE_LATENCY`, `LOW_HEAP`, `STACK_PRESSURE`, `TASK_STARVATION`, `WATCHDOG` (mock) | [tests/unit/test_stage4.c](file:///d:/Projects/College/USOS/tests/unit/test_stage4.c) |
| **Demonstrated in Wokwi (`Wokwi Simulation Validated`)** | `TIMEOUT`, `COMM_FAILURE`, `BUS_NACK`, `BUS_UNAVAILABLE`, `NAN_VALUE`, `OUT_OF_RANGE`, `STUCK_VALUE`, `MISSED_SAMPLES` | [examples/stage4_fault_injection](file:///d:/Projects/College/USOS/examples/stage4_fault_injection/main/main.c) & [Stage4_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage4_Benchmark_Report.md) |
| **Not Yet Demonstrated in Wokwi** | `EXCESSIVE_LATENCY`, `LOW_HEAP`, `STACK_PRESSURE`, `TASK_STARVATION`, `WATCHDOG` | Covered in host tests only |
| **Physical Hardware (`Physical Hardware Validation Pending`)** | All physical sensor/bus fault scenarios (disconnected wires, real I2C NACKs, noisy ADC) | Deferred until ESP32 + sensors are arranged |

### Interpretation of Stage 3 & Stage 4 Results

1. **What Stage 3 established:** Stage 3 built a deterministic, zero-`malloc` observation pipeline tracking sensor reads/latencies/anomalies, bus errors, FreeRTOS task/heap/CPU metrics, and USOS's own static RAM and queue peaks.
2. **What Stage 4 added:** Stage 4 converts those raw observations into `0–100` factor-weighted health scores, hysteresis-stabilized states (`HEALTHY`, `DEGRADED`, `FAULT`, `RECOVERY`), deduplicated fault classifications, and a bounded 32-entry fault history ring buffer.
3. **Incremental layering:** Stage 4 consumes Stage 3's read-only observation snapshots without replacing or duplicating Stage 3 monitors—preserving clean separation for Stage 5 (Recovery) and Stage 6 (Adaptive Sampling), which are **not yet implemented**.
4. **Resource cost:** Adding the complete Health & Fault Engine on top of Stage 3 required **+912 B of DRAM**, **+4,172 B of Flash**, **0 B of IRAM**, and **+0.1% CPU** in Wokwi (`0.5%` total CPU).
5. **ESP32 headroom:** Combined Stage 1–4 net overhead vs. the conventional app (`+7,456 B` DRAM, `+8,512 B` Flash) uses ~4.1% of ESP32 static DRAM and ~0.8% of a 1 MB app partition, leaving `295,328 B` free heap and `61.5%` stack headroom on `usos_task`.
6. **What Wokwi demonstrates:** Wokwi confirms that USOS initializes cleanly before `app_main()`, monitors 4 sensors at `0.5%` CPU with `0` queue drops, detects injected faults without duplicate spam, and recovers `HEALTHY → DEGRADED → FAULT → DEGRADED → HEALTHY` via hysteresis.
7. **What remains unverified:** Physical ESP32 hardware timing, real electrical bus/sensor faults, long-duration soak stability beyond 43 seconds, and automated recovery/adaptive sampling (Stages 5–6) remain pending.

---

## Installation and Setup

### 1. Prerequisites
- **ESP-IDF v5.x** (with CMake, Ninja, and `xtensa-esp32-elf-gcc`)
- **Wokwi Simulator** VS Code extension (optional, for virtual ESP32 testing) or a physical ESP32 board
- **Host C Compiler** (`gcc` + `cmake`, optional, for running host unit tests)

### 2. Build & Run ESP-IDF Examples (ESP-IDF PowerShell)
```powershell
git clone <repo-url>
cd USOS\examples\baseline_sensors
idf.py set-target esp32
idf.py build
```
- **In Wokwi:** Open [examples/baseline_sensors/diagram.json](file:///d:/Projects/College/USOS/examples/baseline_sensors/diagram.json) (or [examples/stage2_wrap_proof/diagram.json](file:///d:/Projects/College/USOS/examples/stage2_wrap_proof/diagram.json)) and click **Play** (`Wokwi: Start Simulator`).
- **On Physical ESP32:** Run `idf.py -p <PORT> flash monitor`.

### 3. Run Host Unit Tests
```powershell
cmake -S tests/unit -B tests/build
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```

*(Dashboard setup instructions for FastAPI, PostgreSQL, and React + Vite will be added in Phase 4-1, Stage 7.)*

---

## Usage Example (Zero-Boilerplate Stage 8 Integration)

Application code requires **only** `#include "usos.h"` and `USOS_ADAPTER(...)` (with `usos_register_adapter(TARGET ${COMPONENT_LIB})` in `main/CMakeLists.txt`). CMake automatically generates `__wrap_*`, `__real_*`, and trampoline glue in the build directory and propagates `-Wl,--wrap=<symbol>` to the final executable (see [examples/baseline_sensors](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/main.c)):

```c
#include <usos.h>

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-baseline-01",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main", .address_or_pin = 4,
                          .min_rate_ms = 2000, .max_rate_ms = 10000,
                          .adaptive_allowed = true, .wrapped_symbol = "DHT_Read"),
        USOS_SENSOR_BMP280("bmp_env", .bus_port = 0, .address_or_pin = 0x76,
                           .min_rate_ms = 500, .max_rate_ms = 5000,
                           .adaptive_allowed = true, .wrapped_symbol = "BMP280_ReadPressure")
    }
);

void app_main(void) {
    // Existing application logic remains unchanged — zero USOS_* calls required
    while (1) {
        DHT_Read(&temperature);
        BMP280_ReadPressure(&pressure);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

---

## Documentation

- [Software Requirements Specification (SRS.md)](file:///d:/Projects/College/USOS/SRS.md)
- [System & Software Architecture (Architecture.md)](file:///d:/Projects/College/USOS/Architecture.md)
- [Development Roadmap (Roadmap.md)](file:///d:/Projects/College/USOS/Roadmap.md)
- [API & Adapter Specification (docs/design/API_Specification.md)](file:///d:/Projects/College/USOS/docs/design/API_Specification.md)
- [Telemetry & JSON Schema Specification (docs/design/Telemetry_Specification.md)](file:///d:/Projects/College/USOS/docs/design/Telemetry_Specification.md)
- [Test & Evaluation Strategy (docs/testing/Test_Strategy.md)](file:///d:/Projects/College/USOS/docs/testing/Test_Strategy.md)
- [ADR-001: Build Framework & Integration Mechanism](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md)
- [ADR-002: Core Reliability & Telemetry Design](file:///d:/Projects/College/USOS/docs/architecture/ADR-002-Core-Reliability-and-Telemetry-Design.md)
- [Stage 3 Benchmark Report (docs/testing/Stage3_Benchmark_Report.md)](file:///d:/Projects/College/USOS/docs/testing/Stage3_Benchmark_Report.md)
- [Stage 4 Benchmark & Validation Report (docs/testing/Stage4_Benchmark_Report.md)](file:///d:/Projects/College/USOS/docs/testing/Stage4_Benchmark_Report.md)
- [Stage 5 Recovery Engine Report (docs/testing/Stage5_Recovery_Report.md)](file:///d:/Projects/College/USOS/docs/testing/Stage5_Recovery_Report.md)
- [Stage 6 Adaptive Benchmark Report (docs/testing/Stage6_Benchmark_Report.md)](file:///d:/Projects/College/USOS/docs/testing/Stage6_Benchmark_Report.md)
- [Stage 7 Telemetry & Dashboard Benchmark Report (docs/testing/Stage7_Telemetry_Benchmark_Report.md)](file:///d:/Projects/College/USOS/docs/testing/Stage7_Telemetry_Benchmark_Report.md)
- [Stage 8 Integration & DX Report (docs/testing/Stage8_Integration_Report.md)](file:///d:/Projects/College/USOS/docs/testing/Stage8_Integration_Report.md)
- [Wokwi Real Drivers Manual Validation Guide (docs/testing/Wokwi_Real_Drivers_Validation_Guide.md)](file:///d:/Projects/College/USOS/docs/testing/Wokwi_Real_Drivers_Validation_Guide.md)
- [Project Journal & Changelog (CHANGELOG.md)](file:///d:/Projects/College/USOS/CHANGELOG.md)
- [Contributing Guidelines (CONTRIBUTING.md)](file:///d:/Projects/College/USOS/CONTRIBUTING.md)

---

## Future Development

Phase 4-2 explores cross-component fault correlation, sensor degradation trend analysis, and optional TinyML anomaly detection or sensor fusion—strictly after the core deterministic reliability middleware is validated.

