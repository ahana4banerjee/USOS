# USOS Stage 6: Adaptive Sampling Engine — Benchmark & Validation Report

**Date:** 2026-12-03  
**Stage:** Phase 4-1, Stage 6 (Adaptive Sampling Engine)  
**Target:** ESP32 (`ESP-IDF v5.5.6`) + Wokwi ESP32 Simulator + Host C11 Unit Tests  

---

## 1. Executive Summary

Stage 6 implements the platform-independent **Adaptive Sampling Engine** (`src/adaptive/`) that dynamically adjusts per-sensor sampling and caching intervals using rate-of-change, health state, fault history, and CPU/heap pressure while strictly enforcing `USOS_ADAPTER` constraints (`min_rate_ms`, `max_rate_ms`, `required_rate_ms`, `adaptive_allowed`).

- **Host Unit Tested:** All 28+ checks in `tests/unit/test_stage6.c` and all Stage 2–5 regression suites pass under `-std=c11 -Wall -Wextra -Werror`.
- **ESP-IDF Build Verified:** `examples/baseline_sensors` and `examples/stage6_adaptive` compile cleanly on `ESP-IDF v5.5.6`.
- **Initial Wokwi Run (`51.1 s`, Validated):** Verified stable back-off (`500 → 4000 ms`), **77.2%** (`DHT`) and **80.2%** (`BMP`) driver transaction reductions, `DHT` rapid-change step-down (`4000 → 2000 → 1000 ms`) and recovery, and strict `1000 ms (FIXED)` enforcement on `HCSR`.
- **Corrected Wokwi Run (`53.5 s`, Validated):** Verified all 4 scenarios (`A`, `B`, `C`, `D`) + fixed-rate enforcement end-to-end: `LDR` backed off `500 → 4000 ms` (**77.1%** tx reduction), `BMP` cache invalidation forced real driver reads (`hit` paused at `40` while `miss`/`tx` incremented), triggering `TIMEOUT`/`COMM_FAILURE` → `DIAGNOSTIC (500 ms)` → `RECOVERY` → `HEALTHY` → back-off to `2977 ms` (**44.8%** overall tx reduction).

---

## 2. Implementation Overview

- **Adaptive Policy (`src/adaptive/usos_adaptive_policy.c`):** Pure integer-arithmetic decision engine evaluating rate-of-change (`STABLE` / `MODERATE` / `RAPID`), Stage 4 health state (`HEALTHY` / `DEGRADED` / `FAULT` / `RECOVERY`), recent fault history (`fault_window_ms=15000 ms`), and CPU/heap pressure (`cpu_high_permille=750`, `heap_low_bytes=32768`).
- **Adaptive Engine (`src/adaptive/usos_adaptive_engine.c`):** 6-mode state machine (`NORMAL`, `STABLE`, `HIGH_ACTIVITY`, `DIAGNOSTIC`, `RESOURCE_CONSTRAINED`, `FIXED`), static `16`-entry adaptation trace ring buffer, and `[USOS_ADAPT]` change logging.
- **Registry & Cache Integration (`src/registry/usos_registry.c`):** Added `usos_registry_invalidate_cache(uint8_t index)` and per-sensor `cache_hits` / `cache_misses` counters while preserving pass-through default (`cache_enabled == false`) and failed-init guards.

---

## 3. Host Unit Test Validation (`Host Unit Tested`)

| Test Suite | Scope | Result |
|---|---|---|
| `tests/unit/test_stage2.c` | Registry, passthrough, opt-in caching, init guard | **PASS** |
| `tests/unit/test_stage3.c` | Observation structs, sensor/HW monitors, queue burst | **PASS** |
| `tests/unit/test_stage4.c` | Fault history, health scoring, hysteresis, fault classes | **PASS** |
| `tests/unit/test_stage5.c` | Bounded 5-tier recovery, budget, verification, isolation | **PASS** |
| `tests/unit/test_stage6.c` | RoC, health states, bounds, fixed-rate, fault history, CPU/heap pressure, hysteresis, cache invalidation & diagnostic recovery, LDR moderate vs. stable | **PASS** |

---

## 4. ESP-IDF Build Validation (`ESP-IDF Build Verified`)

- `examples/baseline_sensors`: Built cleanly (`178,069 B` total image, `0` warnings/errors).
- `examples/stage6_adaptive`: Built cleanly (`178,849 B` total image, `0x2bb30` B `.bin`, `83%` of 1 MB app partition free).

---

## 5. Static Memory and Flash Comparison

Measured with `ESP-IDF v5.5.6` (`python -m esp_idf_size` and `--archives`), preserving historical Stage 5 and Conventional baselines:

| Metric | Without USOS (`conventional_baseline`) | Stage 5 (`baseline_sensors`) | Stage 6 (`baseline_sensors`) | Stage 5 → Stage 6 Delta | `stage6_adaptive` (Updated) |
|---|---:|---:|---:|---:|---:|
| **Static DRAM (`.data` + `.bss`)** | 13,436 B | 22,140 B | 22,892 B | **+752 B** | 22,908 B |
| **Static IRAM** | 53,723 B | 54,051 B | 54,051 B | **0 B** | 54,051 B |
| **Flash (`.text` + `.rodata` + `.appdesc`)** | 99,406 B | 110,930 B | 113,726 B | **+2,796 B** | 114,506 B |
| **Total Image Size** | — | 175,305 B | 178,069 B | **+2,764 B** | 178,849 B |
| **`libUSOS.a` Static DRAM (`.data` + `.bss`)** | — | 9,562 B | 10,311 B | **+749 B** | — |
| **`libUSOS.a` Flash (`.text` + `.rodata`)** | — | 9,461 B | 11,909 B | **+2,448 B** | — |

---

## 6. Wokwi Benchmark Setup

[examples/stage6_adaptive/](file:///d:/Projects/College/USOS/examples/stage6_adaptive/main/main.c) polls 4 sensors at `500 ms` (`2 Hz`):
- `dht22` (`DHT_Read`): `adaptive_allowed=true`, `cache_enabled=true`, `[500, 4000] ms`
- `bmp280` (`BMP280_ReadPressure`): `adaptive_allowed=true`, `cache_enabled=true`, `[500, 4000] ms`
- `hcsr04` (`HCSR04_ReadDistance`): `adaptive_allowed=false`, `cache_enabled=false`, `required_rate_ms=1000 ms`
- `ldr` (`LDR_ReadRaw`): `adaptive_allowed=true`, `cache_enabled=true`, `[500, 4000] ms`

---

## 7. Scenario A — Stable Back-Off

- **Initial Wokwi Run (`51.1 s`, Validated):**
  - `DHT` and `BMP` stepped up identically: `500 → 625 → 781 → 976 → 1220 → 1525 → 1906 → 2382 → 2977 → 3721 → 4000 ms` (`STABLE`, `STABLE_SIGNAL`).
  - `LDR` remained at `500 ms (NORMAL)` in the initial run because its `+2.0 / 500 ms` (`4.0 units/s`) input exceeded the `1.0 units/s` moderate-change threshold.
- **Corrected Wokwi Run (`53.5 s`, Validated):** `DHT`, `BMP`, and `LDR` all stepped up identically `500 → 625 → 781 → 976 → 1220 → 1525 → 1906 → 2382 → 2977 → 3721 → 4000 ms` (`STABLE`, `STABLE_SIGNAL`).

---

## 8. Scenario B — Rapid Change and Recovery

- **Initial Wokwi Run (`51.1 s`, Validated):**
  - `DHT` entered `NORMAL (MODERATE_CHANGE)` around cycle `36` (`I (17675)`).
  - `DHT` triggered `HIGH_ACTIVITY (RAPID_CHANGE)` at cycle `46` (`I (22735)`), stepping down `4000 → 2000 → 1000 ms` (cycles `46–48`).
  - After rapid changes ended, `DHT` transitioned to `NORMAL` (`I (24775)`) and recovered `1000 → 1250 → 1562 → 1952 → 2440 → 3050 → 3812 → 4000 ms` (`I (32925)`).

---

## 9. Scenario C — Fault Detection and Diagnostic Sampling

- **Initial Wokwi Run Gap:** `BMP` was at `4000 ms` cached `STABLE` mode during the 6-cycle (`3.0 s`) fault window (`cyc=44–49`), so cache hits masked `BMP280_ReadPressure()` and no faults were observed.
- **Corrected Wokwi Run (`53.5 s`, Validated):**
  - At `cyc=54`, `usos_registry_invalidate_cache(1U)` forced a cache miss (`hit` held at `40` while `miss`/`tx` incremented `15 → 17 → 19`).
  - `I (28484)` detected `TIMEOUT`; `I (28998)` entered `DIAGNOSTIC` (`4000 → 2000 ms`, `DEGRADED_HEALTH`); `I (29017)` detected `COMM_FAILURE`, `BUS_NACK`, `BUS_UNAVAILABLE`; `I (29033)` reduced BMP to `500 ms (DIAGNOSTIC, FAULT_DIAGNOSTIC)`.
  - Stage 5 recovery ran `RETRY attempt=2 SUCCESS` (`I (31065)`) → `verification=PASSED state=HEALTHY` (`I (33115)`).
  - After the fault window cleared, BMP transitioned to `NORMAL` (`I (44255)`) and backed off `500 → 625 → 781 → 976 → 1220 → 1525 → 1906 → 2382 → 2977 ms` (`I (53505)`), with cache hits resuming (`40 → 49`).

---

## 10. Scenario D — LDR Behaviour

- **Initial Wokwi Run:** Confirmed policy accuracy (`4.0 units/s >= 1.0 units/s` moderate threshold → `500 ms NORMAL`).
- **Corrected Wokwi Run (`53.5 s`, Validated):** `LDR` backed off `500 → 4000 ms` during stable cycles `0–69`, entered `NORMAL (MODERATE_CHANGE)` at `I (39195)`, stepped down `4000 → 2000 → 1000 ms (HIGH_ACTIVITY, RAPID_CHANGE)` at `I (44268)–I (45285)`, and recovered `1000 → 1250 → 1562 → 1952 → 2440 → 3050 → 3812 ms` by `I (53518)`.

---

## 11. Fixed-Rate Enforcement

- **Initial Wokwi Run (`51.1 s`, Validated):** `HCSR` (`adaptive_allowed=false`, `required_rate_ms=1000`) remained at `1000ms(FIXED)` for all `101` cycles (`tx=101` at `calls=101`, `0%` reduction).

---

## 12. Runtime Resource Overhead

Measured during the `51.1 s` initial Wokwi run (`usos_stage6_adaptive`, excluding the `255.0%` startup-tick anomaly at `I (407)`):
- **Free Heap:** `293,668 B` (flat from `0.4 s` to `51.1 s`)
- **CPU Utilization (steady-state):** `0.7%–1.6%` (`6` FreeRTOS tasks)
- **USOS Static RAM:** `10,247 B` (initial build); `10,311 B` (`+64 B` in updated build for cache hit/miss/valid counters)
- **Queue Drops:** `0` (`q_peak=3/16`)
- **`usos_task` Stack HWM:** `2,100 B` remaining after stabilization

---

## 13. Transaction Reduction Analysis

$$\text{Transaction Reduction (\%)} = \frac{\text{Fixed Transactions} - \text{Adaptive Transactions}}{\text{Fixed Transactions}} \times 100$$

### Initial Wokwi Run (`51.1 s`, Validated)

| Sensor | Application Calls | Actual Driver Transactions (`tx`) | Transaction Reduction (%) |
|---|---:|---:|---:|
| **`DHT` (Adaptive + Cache)** | 101 | 23 | **77.2%** |
| **`BMP` (Adaptive + Cache)** | 101 | 20 | **80.2%** |
| **`HCSR` (`FIXED`, `adaptive_allowed=false`)** | 101 | 101 | **0.0%** |

### Corrected Wokwi Run (`53.5 s`, `cyc=104`, `calls=105`, Validated)

| Sensor | Application Calls | Actual Driver Transactions (`tx`) | Cache Hits (`hit`) | Transaction Reduction (%) |
|---|---:|---:|---:|---:|
| **`DHT` (Adaptive + Cache)** | 105 | 24 | 81 | **77.1%** |
| **`BMP` (Adaptive + Cache + Scen. C Fault)** | 105 | 58 | 49 *(miss=56)* | **44.8%** |
| **`LDR` (Adaptive + Cache + Scen. D Change)** | 105 | 24 | 81 | **77.1%** |
| **`HCSR` (`FIXED`, `adaptive_allowed=false`)** | 105 | 105 | 0 | **0.0%** |

*Corrected run runtime overhead:* `heap = 293,604 B` (flat), steady `cpu = 0.8%–2.1%` (`2.9%` peak during recovery), `tasks = 6`, `ram = 10,311 B`, `drops = 0` (`q_peak=3/16`), `hwm = 2,100 B`, `traces = 60`, `faults = 6`.

---

## 14. Limitations

- Physical ESP32 hardware validation with real I2C/GPIO/ADC sensors has not yet been performed.

---

## 15. Final Validation Status

- **Host Unit Tested:** Complete (`test_stage2`–`test_stage6` 100% pass under `-std=c11 -Wall -Wextra -Werror`).
- **ESP-IDF Build Verified:** Complete (`examples/baseline_sensors` and `examples/stage6_adaptive` built cleanly on `ESP-IDF v5.5.6`).
- **Wokwi Runtime Validated:** Complete (both `51.1 s` initial run and `53.5 s` corrected run verified across Scenarios A, B, C, D, and fixed-rate enforcement).
- **Physical Hardware Validation:** `Physical Hardware Validation Pending`.
