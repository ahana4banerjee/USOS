# USOS Stage 6: Adaptive Sampling Engine — Benchmark & Validation Report

**Date:** 2026-12-03  
**Stage:** Phase 4-1, Stage 6 (Adaptive Sampling Engine)  
**Target:** ESP32 (`ESP-IDF v5.5.6`) + Host C11 Unit Tests  

---

## 1. Executive Summary

Stage 6 implements the platform-independent **Adaptive Sampling Engine** (`src/adaptive/`) that dynamically adjusts per-sensor sampling and caching intervals in response to Stage 3/4 observations while strictly enforcing `USOS_ADAPTER` constraints (`min_rate_ms`, `max_rate_ms`, `required_rate_ms`, `adaptive_allowed`).

---

## 2. Host Unit Test Validation (`Host Unit Tested`)

All host unit tests compiled cleanly with `-std=c11 -Wall -Wextra -Werror` and passed 100%:

| Test Suite | Scope | Result |
|---|---|---|
| `tests/unit/test_stage2.c` | Registry, passthrough, caching, init guard | **PASS** |
| `tests/unit/test_stage3.c` | Observation structs, sensor/HW monitors, queue burst | **PASS** |
| `tests/unit/test_stage4.c` | Fault history, health scoring, hysteresis, fault classes | **PASS** |
| `tests/unit/test_stage5.c` | Bounded 5-tier recovery, budget, verification, isolation | **PASS** |
| `tests/unit/test_stage6.c` | All 23 Stage 6 checks: RoC, health states, fixed-rate & bounds, fault history, CPU/heap pressure, hysteresis, cache/passthrough, independent schedules | **PASS** |

---

## 3. Resource Overhead Comparison (Without USOS vs. With USOS Stage 6)

Static memory and Flash measured with `ESP-IDF v5.5.6` (`python -m esp_idf_size` and `--archives`):

| Metric | Without USOS (`conventional_baseline`) | Stage 5 (`baseline_sensors`) | Stage 6 (`baseline_sensors`) | Stage 5 → Stage 6 Delta | `stage6_adaptive` |
|---|---:|---:|---:|---:|---:|
| **Static DRAM (`.data` + `.bss`)** | 13,436 B | 22,140 B | 22,828 B | **+688 B** | 22,844 B |
| **Static IRAM** | 53,723 B | 54,051 B | 54,051 B | **0 B** | 54,051 B |
| **Flash (`.text` + `.rodata` + `.appdesc`)** | 99,406 B | 110,930 B | 113,666 B | **+2,736 B** | 114,186 B |
| **Total Image Size** | — | 175,305 B | 178,009 B | **+2,704 B** | 178,529 B (`0x2b9f0` B `.bin`, 83% free) |
| **`libUSOS.a` Static DRAM (`.data` + `.bss`)** | — | 9,562 B | 10,247 B | **+685 B** | — |
| **`libUSOS.a` Flash (`.text` + `.rodata`)** | — | 9,461 B | 11,853 B | **+2,392 B** | — |

---

## 4. Wokwi Benchmark Procedure & Pending Runtime Measurements

[examples/stage6_adaptive/](file:///d:/Projects/College/USOS/examples/stage6_adaptive/main/main.c) is built cleanly for ESP32 (`0x2b9f0` B `.bin`) and instruments both fixed-rate (`hcsr04`, `adaptive_allowed=false`, `required_rate_ms=1000`) and adaptive cached sensors (`dht22`, `bmp280`, `ldr`, `min_rate_ms=500`, `max_rate_ms=4000`, `cache_enabled=true`) at a 2 Hz (`500 ms`) application polling loop:

- **Scenario A (Cycles 0–29, 0–15 s):** Stable readings → intervals step up `500 → 4000 ms`, reducing actual driver transactions (`tx`) relative to `calls`.
- **Scenario B (Cycles 30–43, 15–22 s):** Rapid temperature swings on `DHT_Read` → `HIGH_ACTIVITY` steps `dht22` interval back down toward `500 ms`.
- **Scenario C (Cycles 44–67, 22–34 s):** Timeout faults on `BMP280_ReadPressure` → `DIAGNOSTIC` mode (`500 ms`) + `[USOS_ADAPT]` trace, then gradual recovery.

### Transaction Reduction Formula
$$\text{Transaction Reduction (\%)} = \frac{\text{Fixed Transactions} - \text{Adaptive Transactions}}{\text{Fixed Transactions}} \times 100$$

| Metric (Wokwi Runtime) | Fixed-Rate (`hcsr04` / Baseline) | Adaptive (`dht22`, `bmp280`, `ldr`) | Status |
|---|---|---|---|
| **Total driver transactions (`tx`)** | *Pending Wokwi run* | *Pending Wokwi run* | Ready in `stage6_adaptive` |
| **Transaction Reduction (%)** | — | *Pending Wokwi run* | Ready in `stage6_adaptive` |
| **Average CPU utilization (%)** | *Pending Wokwi run* | *Pending Wokwi run* | Ready in `stage6_adaptive` |
| **Free heap (B)** | *Pending Wokwi run* | *Pending Wokwi run* | Ready in `stage6_adaptive` |
| **Adaptation trace events** | — | *Pending Wokwi run* | Ready in `stage6_adaptive` |

> [!NOTE]
> `wokwi-cli` is not installed in this build environment, so live Wokwi runtime metrics for `stage6_adaptive` are marked pending until executed in the Wokwi VS Code simulator.

---

## 5. Validation Status

- **Host Unit Tested:** Complete (`tests/unit/test_stage6.c`, 100% pass under `-Wall -Wextra -Werror`, plus `test_stage2`–`test_stage5` regression pass).
- **ESP-IDF Build Verified:** Complete (`examples/baseline_sensors` and `examples/stage6_adaptive` built cleanly on `ESP-IDF v5.5.6`).
- **Wokwi Simulation Validated:** Pending VS Code Wokwi execution (`wokwi-cli` not installed).
- **Physical Hardware Validation:** `Physical Hardware Validation Pending`.
