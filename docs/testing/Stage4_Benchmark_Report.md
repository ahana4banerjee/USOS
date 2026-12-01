# Stage 4 Benchmark & Validation Report — Conventional vs. USOS (ESP32 / ESP-IDF v5.5.6)

**Date:** 2026-12-01  
**Stage:** Phase 4-1, Stage 4 (Health and Fault Engine)  
**Projects Compared:**
- **Conventional (No USOS):** [examples/conventional_baseline](file:///d:/Projects/College/USOS/examples/conventional_baseline/main/main.c)
- **With USOS (Stage 4 Healthy Baseline):** [examples/baseline_sensors](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/main.c)
- **With USOS (Stage 4 Fault Injection):** [examples/stage4_fault_injection](file:///d:/Projects/College/USOS/examples/stage4_fault_injection/main/main.c)

---

## 1. Build-Time Memory Comparison (`esp_idf_size`)

| Metric | Conventional (No USOS) | With USOS (Stage 4) | Overhead (Delta) | % of ESP32 Budget |
|---|---:|---:|---:|---|
| **Static DRAM (`.data` + `.bss`)** | 13,436 B (7.4%) | 20,852 B (11.5%) | **+7,416 B (~7.24 KB)** | 4.10% of 180,736 B DRAM |
| **IRAM** | 53,723 B (41.0%) | 54,051 B (41.2%) | **+328 B** | 0.25% of 131,072 B IRAM |
| **Flash (`.text` + `.rodata` + `.appdesc`)** | 99,406 B | 107,678 B | **+8,272 B (~8.08 KB)** | 0.79% of 1 MB app partition |
| **Total Image Size (`.map`)** | 163,421 B | 172,021 B | **+8,600 B (~8.40 KB)** | — |
| **`libUSOS.a` Static RAM (`.bss` + `.data`)** | — | 8,313 B *(reported)* | **+902 B over Stage 3** | Exact runtime match (`ram=8313B`) |

---

## 2. Live Runtime Comparison (Wokwi ESP32 Simulation)

### Steady-State Healthy Comparison

| Metric | Conventional (No USOS) | With USOS (Stage 4 `baseline_sensors`) | Delta / Notes |
|---|---:|---:|---|
| **FreeRTOS Tasks** | 5 | 6 | **+1** (`usos_task`) |
| **Steady Free Heap** | 302,784 B | 295,328 B | **-7,456 B** (static DRAM + `esp_timer`/log init; zero runtime leak over 43s) |
| **CPU Utilization** | 0% *(integer truncated)* | **0.5%** *(0.1% resolution)* | Sub-1% overhead for Observation + Health + Fault Engine |
| **USOS-Reported Static RAM** | — | **8,313 B** | Covers all USOS `.bss` + `.data` tables & 32-entry fault ring |
| **Health State / Faults** | N/A | **`100(HEALTHY)` / `faults=0`** | Continuous 4-sensor monitoring |
| **Queue Peak / Drops** | — | `0/0/16` / **`drops=0`** | Zero dropped events |
| **Supervisor Stack HWM (Free)** | — | **2,520 B** / 4,096 B | **1,576 B** peak used (61.5% safety margin) |

---

## 3. Wokwi Fault-Injection State Trace (`examples/stage4_fault_injection`)

Observed deterministic state progression across the 30-second cycle:
- **Cycles 0–2:** `SYS=HEALTHY(99)` `[comm=100 val=100 lat=100 fresh=95 rt=100 mem=100]`, `faults=0`
- **Cycles 3–4 (`BMP280` `-2`):** `TIMEOUT` emitted → `SYS=DEGRADED(93 → 90)`
- **Cycle 5 (`BMP280` 3rd error):** `COMM_FAILURE`, `BUS_NACK`, `BUS_UNAVAILABLE` emitted → **`SYS=FAULT(89)`**, `faults=4`
- **Cycles 6–8 (`DHT22` `NAN` + `140.0`):** `NAN_VALUE`, `OUT_OF_RANGE` emitted → `SYS=FAULT(91 → 89)`
- **Cycles 9–12 (`HCSR04` `TIMEOUT` at cyc=10):** `SYS=DEGRADED(88 → 85 → 94)`
- **Cycles 13–32 (Recovery window + `LDR` `STUCK_VALUE` at cyc=15):** **`SYS=HEALTHY(94 → 96)`** (full hysteresis recovery back to `HEALTHY`)
- **Cycle 33–36:** Next 30-cycle round cleanly re-triggers `DEGRADED(90 → 87) → FAULT(85)`
