# Stage 4 Benchmark & Validation Report — Conventional vs. USOS (ESP32 / ESP-IDF v5.5.6)

**Date:** 2026-12-01 *(Audited & Corrected)*  
**Stage:** Phase 4-1, Stage 4 (Health and Fault Engine)  
**Projects Compared:**
- **Conventional (No USOS):** [examples/conventional_baseline](file:///d:/Projects/College/USOS/examples/conventional_baseline/main/main.c) (`2bf82ed`)
- **With USOS (Stage 4 Healthy Baseline):** [examples/baseline_sensors](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/main.c) (`12909e3`)
- **With USOS (Stage 4 Fault Injection):** [examples/stage4_fault_injection](file:///d:/Projects/College/USOS/examples/stage4_fault_injection/main/main.c) (`12909e3`)

---

## 1. Benchmark Methodology & Environment

- **Target MCU & Simulation:** ESP32 dual-core Xtensa LX6 (`160 MHz`, `2 MB` flash, `1 MB` app partition) simulated in **Wokwi Simulator** (VS Code extension).
- **Framework & Toolchain:** **ESP-IDF v5.5.6** (`xtensa-esp32-elf-gcc 14.2.0`, `-O3`/default release optimization).
- **Build Configuration (`sdkconfig.defaults`):** `CONFIG_FREERTOS_USE_TRACE_FACILITY=y`, `CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS=y`, `CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER=y`, `CONFIG_USOS_MAX_TRACKED_TASKS=24`, `CONFIG_USOS_OBS_QUEUE_LEN=16`, `CONFIG_USOS_FAULT_HISTORY_SIZE=32`.
- **Static Size Measurement:** `python -m esp_idf_size --archives --diff` and `--archive_details libUSOS.a` on generated `.map` files.
- **Runtime Observation:**
  - Healthy baseline (`baseline_sensors`): ~43 seconds continuous serial output (`t=0.4 s` to `t=43.4 s`) at `1 Hz` sensor polling.
  - Fault-injection (`stage4_fault_injection`): ~38 seconds continuous serial output covering a 30-cycle (`30 s`) deterministic fault-injection schedule plus the start of the second cycle.
  - Physical ESP32 hardware validation: **Pending** (not yet executed).

---

## 2. Build-Time Memory Comparison (`esp_idf_size`)

| Metric | Conventional (No USOS) | With USOS (Stage 4) | Net Overhead (Delta) | % of ESP32 Budget |
|---|---:|---:|---:|---|
| **Static DRAM (`.data` + `.bss`)** | 13,436 B (7.4%) | 20,892 B (11.6%) | **+7,456 B (~7.28 KB)** | 4.13% of 180,736 B DRAM |
| **IRAM** | 53,723 B (41.0%) | 54,051 B (41.2%) | **+328 B** | 0.25% of 131,072 B IRAM |
| **Flash (`.text` + `.rodata` + `.appdesc`)** | 99,406 B | 107,918 B | **+8,512 B (~8.31 KB)** | 0.81% of 1 MB app partition |
| **Total Image Size (`.map`)** | 163,421 B | 172,261 B | **+8,840 B (~8.63 KB)** | — |
| **`libUSOS.a` Gross Static RAM (`.bss` + `.data`)** | — | **8,313 B** (`8,305 + 8`) | **+902 B over Stage 3** | Matches `ram=8313B` at runtime |

### Static RAM Reconciliation (`8,313 B` vs. `+7,456 B`)
- **`8,313 B` (`libUSOS.a` `.dram0.bss` + `.dram0.data`)** represents the **entire gross static RAM** owned by the `USOS` library (and matches `usos_resource_monitor`'s `ram=8313B` to the byte).
- **Net DRAM overhead (`+7,456 B`)** is `857 B` *lower* than `8,313 B` because `conventional_baseline`'s `main.c` allocates its own `static TaskStatus_t buf[24]` (`864 B` in `libmain.a .bss`) for CPU measurement, whereas `baseline_sensors` delegates task tracking to `libUSOS.a` (`libmain.a .bss` = `4 B` for `s_tick`, yielding a `-860 B` offset in `libmain.a`).

---

## 3. Live Runtime Comparison (Wokwi ESP32 Simulation)

| Metric | Conventional (No USOS) | With USOS (Stage 4 `baseline_sensors`) | Notes |
|---|---:|---:|---|
| **FreeRTOS Tasks** | 5 | 6 | **+1** (`usos_task`) |
| **Free Heap (Steady State)** | 302,784 B | 295,328 B | **-7,456 B** (exact match to net static DRAM delta). No observable heap reduction attributable to runtime leaks was detected during the 43-second observation period (`295,328 B` steady from `t=3.4 s` to `t=43.4 s`). Long-duration soak testing has not been performed. |
| **CPU Utilization *(Indicative Only)*** | `0%` *(boot sample `100%`)* | `0.5%` *(steady; `255.0%` N/A on boot sample #0)* | **Not directly comparable:** `conventional_baseline` uses cumulative-since-boot counters without `portNUM_PROCESSORS` normalization and integer `1%` truncation; USOS uses 1 s delta counters normalized across 2 cores at `0.1%` resolution. |
| **USOS-Reported Static RAM** | — | **8,313 B** | Includes all `libUSOS.a` `.bss` + `.data`; excludes `USOS_ADAPTER` `.rodata` in Flash |
| **Health State / Active Faults** | N/A | **`100(HEALTHY)` / `faults=0`** | 4 sensors monitored continuously |
| **Queue Peak (Interval / All-Time / Capacity)** | — | **`0 / 0 / 16`** | `0` events queued at sample instant / `0` burst peak (drained immediately by `usos_task` at priority 3) / `16`-event static capacity |
| **Dropped Events** | — | **`0`** | `obs_queue_drops = 0` |
| **Supervisor Stack HWM (Free)** | — | **2,520 B** / 4,096 B | `1,576 B` peak stack used (`61.5%` remaining headroom) |

---

## 4. Fault-Injection Trace & Hysteresis Verification (`examples/stage4_fault_injection`)

### Implemented Thresholds & Hysteresis Rules (`usos_health_engine.c`)
- **Score Thresholds:** `HEALTHY → DEGRADED` (`< 80`), `DEGRADED → FAULT` (`< 50` or critical fault), `DEGRADED/FAULT → HEALTHY` (`>= 85`, 5-point hysteresis band).
- **Consecutive Streaks:** `consecutive_bad_for_degraded = 2`, `consecutive_bad_for_fault = 3`, `consecutive_good_for_healthy = 3`.
- **System Escalation:** `SYS` state reflects the worst component state (`FAULT` if `faulted_components > 0`, `DEGRADED` if `degraded_components > 0`), even when the multi-sensor average score remains `>= 80`.

### Observed 30-Cycle Wokwi Progression
- **Cycles 0–2:** `SYS=HEALTHY(99)` `[comm=100 val=100 lat=100 fresh=95 rt=100 mem=100]`, `faults=0`.
- **Cycle 3 (`BMP280` `-2` #1):** `BMP280` score drops `< 80` on event + tick (`bad_streak=2`) → `BMP280` enters `DEGRADED`, escalating `SYS` to **`DEGRADED(93)`**.
- **Cycle 4 (`BMP280` `-2` #2):** `TIMEOUT` emitted → `SYS=DEGRADED(90)`, `faults=1`.
- **Cycle 5 (`BMP280` `-2` #3):** `COMM_FAILURE` (critical), `BUS_NACK`, `BUS_UNAVAILABLE` emitted → `BMP280` enters `FAULT`, escalating `SYS` to **`FAULT(89)`**, `faults=4`.
- **Cycles 6–8 (`DHT22` `NAN` + `140.0`):** `NAN_VALUE` (`cyc=6`) and `OUT_OF_RANGE` (`cyc=7`) emitted → `SYS=FAULT(91 → 89)`, `faults=6`.
- **Cycle 9:** After consecutive good reads, `BMP280` clears `FAULT → HEALTHY`, leaving `DHT22` in `DEGRADED` → **`SYS=DEGRADED(88)`**.
- **Cycles 10–12 (`HCSR04` `TIMEOUT` at cyc=10):** `SYS=DEGRADED(87 → 85 → 94)`, `faults=7`.
- **Cycles 13–32 (Recovery window + `LDR` `STUCK_VALUE` at cyc=15):** Once all components meet `consecutive_good_for_healthy = 3` at score `>= 85`, **`SYS` recovers to `HEALTHY(94 → 96)`** (note: `LDR` `STUCK_VALUE` at `cyc=15` only deducts `20` from `LDR` validity, keeping `LDR` score `>= 80` so `SYS` remains `HEALTHY(92 → 95)`).
- **Cycles 33–36:** Second 30-cycle round cleanly re-triggers `DEGRADED(90 → 87) → FAULT(85)`.

---

## 5. Fault Classification Coverage Matrix

| Fault Class | Host Unit Test (`test_stage4.c`) | Wokwi Simulation (`stage4_fault_injection`) | Deduplicated? |
|---|---|---|---|
| `TIMEOUT` | Verified | Verified (`cyc=4, 10, 33`) | Yes |
| `COMM_FAILURE` | Verified | Verified (`cyc=5, 34`) | Yes |
| `BUS_NACK` | Verified | Verified (`cyc=5, 33`) | Yes |
| `BUS_UNAVAILABLE` | Verified | Verified (`cyc=5, 34`) | Yes |
| `NAN_VALUE` | Verified | Verified (`cyc=6, 35`) | Yes |
| `OUT_OF_RANGE` | Verified | Verified (`cyc=7`) | Yes |
| `STUCK_VALUE` | Verified | Verified (`cyc=15`) | Yes |
| `MISSED_SAMPLES` | Verified | Verified (`cyc=34`) | Yes |
| `EXCESSIVE_LATENCY` | Verified | Not injected in Wokwi | Yes |
| `LOW_HEAP` | Verified | Not injected in Wokwi | Yes |
| `STACK_PRESSURE` | Verified | Not injected in Wokwi | Yes |
| `TASK_STARVATION` | Verified | Not injected in Wokwi | Yes |
| `WATCHDOG` | Verified *(via mock)* | Not injected in Wokwi | Yes |
