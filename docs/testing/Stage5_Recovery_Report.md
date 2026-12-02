# USOS Stage 5: Recovery Engine — Implementation & Validation Report

**Date:** 2026-12-02  
**Stage:** Phase 4-1, Stage 5 (Recovery Engine)  
**Target:** ESP32 (`ESP-IDF v5.5.6`) + Wokwi ESP32 Simulator + Host C11 Unit Tests  

---

## 1. Executive Summary

Stage 5 implements the bounded, tiered **Recovery Engine** (`src/recovery/`) that executes autonomous self-healing in response to Stage 4 faults:

- **5-Tier Bounded Escalation:** `RETRY → REINIT_DRIVER → RESET_HW → TASK_RESTART (opt-in) → ISOLATED`
- **Anti-Thrashing Guarantees:** Per-component `cooldown_ms`, `max_retries`, and `uint32_t`-wraparound-safe sliding-window recovery budgets (`max_recoveries_per_window` within `window_ms`).
- **Post-Recovery Verification:** Rejects stale, cached, error, `NaN`, or out-of-range observations and enforces `verify_timeout_ms` before returning a component to `HEALTHY`.
- **Safe Isolation:** Permanently failed sensors transition to `ISOLATED`, emit `USOS_FAULT_COMPONENT_ISOLATED`, and short-circuit in `usos_wrap_dispatch()` so healthy sensors continue uninterrupted.

---

## 2. Host Unit Test Validation (`Host Unit Tested`)

All host unit tests were compiled with `-std=c11 -Wall -Wextra -Werror` and executed with 100% pass rate:

| Test Suite | Scope | Result |
|---|---|---|
| `tests/unit/test_stage2.c` | Registry, passthrough, caching, init guard | **PASS** |
| `tests/unit/test_stage3.c` | Observation structs, sensor/HW monitors, queue burst | **PASS** |
| `tests/unit/test_stage4.c` | Fault history, health scoring, hysteresis, fault classes | **PASS** |
| `tests/unit/test_stage5.c` | Categories A–F (retry, escalation, budget/wraparound, verification, `TASK_RESTART` opt-in, isolation) | **PASS** |

---

## 3. Resource Overhead Comparison (Without USOS vs. With USOS Stage 5)

Static memory and Flash measured with `ESP-IDF v5.5.6` (`python -m esp_idf_size` and `--archives`); runtime metrics measured in Wokwi ESP32 simulation:

| Metric | Without USOS (`conventional_baseline`) | With USOS Stage 5 (`baseline_sensors`) | Net USOS Overhead | `stage5_fault_injection` |
|---|---:|---:|---:|---:|
| **Static DRAM (`.data` + `.bss`)** | 13,436 B | 22,140 B | **+8,704 B** | 22,148 B |
| **Static IRAM** | 53,723 B | 54,051 B | **+328 B** | 54,051 B |
| **Flash (`.text` + `.rodata` + `.appdesc`)** | 99,406 B | 110,930 B | **+11,524 B** | 111,622 B |
| **`libUSOS.a` Static DRAM (`.data` + `.bss`)** | — | 9,562 B | — | 9,562 B |
| **`libUSOS.a` Flash (`.text` + `.rodata`)** | — | 9,461 B | — | — |
| **FreeRTOS Task Count (Wokwi)** | 5 | 6 | **+1 task (`usos_task`)** | 6 |
| **Free Heap Steady-State (Wokwi)** | 302,784 B | — | — | 294,136 B *(flat cyc 1–100)* |
| **CPU Utilization (Wokwi 1s delta, 2-core)** | ~0% *(app-reported)* | — | — | 0.7%–1.0% steady *(0.5%–2.1% active)* |
| **Observation Queue Drops (Wokwi)** | — | — | — | 0 (`q_peak=2/16`) |
| **`usos_task` Stack HWM (Wokwi)** | — | — | — | 2,228 B remaining |

---

## 4. Wokwi Fault-Injection Simulation Results (`Wokwi Simulation Validated`)

Executed [examples/stage5_fault_injection/](file:///d:/Projects/College/USOS/examples/stage5_fault_injection/main/main.c) in Wokwi for **100+ cycles (`101.1 s`)** with zero crashes, zero queue drops, and zero heap leaks:

| Cycle / Timestamp | Sensor | Injected Fault | Observed Recovery Path & Result |
|---:|---|---|---|
| `0–2` (`0.4s–3.4s`) | All 4 | None (baseline) | `health=100→99(HEALTHY)`, all sensors `IDLE(NONE)`, `ram=9562B` |
| `3–8` (`3.4s–8.5s`) | `BMP280` (`comp=1`) | 3 transient I2C errors (`-2`) | `RECOVERY` at `6.45s` → `RETRY` attempt 1 `SUCCESS` → `VERIFYING(RETRY)` → `PASSED state=HEALTHY` at `8.47s` |
| `10–17` (`10.5s–17.6s`) | `HC-SR04` (`comp=2`) | Permanent disconnect (`reinit` & `hw_reset` fail) | `RETRY (1..3)` → `REINIT_DRIVER` → `RESET_HW` → `ISOLATED (TIERS_EXHAUSTED, attempts=5)` at `17.56s`; wrapper returns `-1` |
| `18–27` (`18.6s–27.7s`) | `DHT22` (`comp=0`) | Driver state corruption (`-1`) | `RETRY (1..3)` failed → `REINIT_DRIVER` `SUCCESS` at `24.64s` → `VERIFYING` → `PASSED state=HEALTHY` at `27.68s` |
| `26–33` (`26.7s–33.7s`) | `BMP280` (`comp=1`) | Hardware bus lockup (`-2`) | `RETRY (1..3)` + `REINIT_DRIVER` failed (4 attempts + 1 from cyc 6 = 5 in 60s window) → `ISOLATED (BUDGET_EXHAUSTED, attempts=5)` at `33.74s` |
| `34–41` (`34.7s–41.8s`) | `LDR` (`comp=3`) | Permanent fault (`-1`) | `RETRY (1..3)` → `REINIT_DRIVER` → `RESET_HW` → `ISOLATED (TIERS_EXHAUSTED, attempts=5)` at `41.81s` |
| `41–100` (`41.8s–101.1s`) | Multi-sensor | `BMP280`, `HC-SR04`, `LDR` isolated | `DHT22` continues reading `24.5C–25.7C` in `IDLE(NONE)`; heap steady at `294,136 B`, `drops=0`, `hwm=2228B` |

---

## 5. Validation Status

- **Host Unit Tested:** Complete (`tests/unit/test_stage5.c`, 100% pass under `-Wall -Wextra -Werror`).
- **Wokwi Simulation Validated:** Complete (`examples/stage5_fault_injection/`, 101s / 100-cycle run verified in Wokwi).
- **Physical Hardware Validation:** `Physical Hardware Validation Pending`.
