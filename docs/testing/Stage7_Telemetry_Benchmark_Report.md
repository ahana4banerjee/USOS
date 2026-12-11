# USOS Stage 7 — Telemetry & Dashboard Benchmark Report

**Document Version:** 1.0.0  
**Date:** 2026-12-11  
**ESP-IDF Version:** `v5.5.6` (`xtensa-esp-elf`)  
**Target Hardware / Simulator:** ESP32 (`160 MHz`, dual-core) via Wokwi + `Wokwi-GUEST` Wi-Fi + `mqtt://broker.hivemq.com:1883` + FastAPI + PostgreSQL + React NOC Dashboard  
**Related Requirements:** `FR-004`, `NFR-004`, `TEL-001`–`TEL-004`, `DSH-001`–`DSH-005`, `PRF-001`–`PRF-006`

---

## 1. Executive Summary

Stage 7 adds end-to-end non-blocking MQTT telemetry, FastAPI ingestion, PostgreSQL persistence, and a React + Vite NOC dashboard on top of USOS Stages 1–6.

Key verified outcomes:
1. **End-to-End Live Pipeline Validated:** Wokwi ESP32 (`usos_baseline_sensors`) connected to `Wokwi-GUEST` Wi-Fi and streamed live JSON batches to `mqtt://broker.hivemq.com:1883`, ingested by FastAPI into PostgreSQL and rendered live on all 5 NOC dashboard tabs (`Overview`, `Sensors`, `Runtime`, `Faults & Recovery`, `Adaptive`).
2. **Zero Impact on Local Reliability (`FR-004`):** Both host unit tests (`test_stage7.c`, `test_e2e_pipeline.py`) and Wokwi runtime confirm `obs_q drops = 0`, `tel_q drops = 0`, and uninterrupted local fault detection, recovery, and adaptive sampling.
3. **Lightweight Telemetry Overhead (`PRF-003`):** In Wokwi (`13` FreeRTOS tasks active including Wi-Fi and lwIP), `usos_task` uses **`0.4%` CPU** and `usos_tel_task` uses **`0.5%` CPU**, with total steady-state system CPU of **`1.7%–5.0%`** and **`122.0 KB–127.7 KB`** free heap (`min = 112.3 KB`).

---

## 2. Test Configurations Compared

| Configuration | Project | Active Features |
|---|---|---|
| **Conventional Baseline** | [examples/conventional_baseline](file:///d:/Projects/College/USOS/examples/conventional_baseline/main/main.c) | Fixed-rate polling of 4 sensors (`1000 ms`), no USOS, no Wi-Fi/MQTT |
| **USOS + Telemetry (Stage 7)** | [examples/baseline_sensors](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/main.c) | Real hardware drivers (`DHT22`, `BMP280`, `HC-SR04`, `LDR`), USOS Stages 2–6, `src/telemetry/`, `esp_wifi`, `esp-mqtt` |

---

## 3. Phase 4-1 Performance Measurements (`PRF-001` to `PRF-006`)

### 3.1 Memory & Flash Footprint (`PRF-001`, `PRF-002`)

Measured via `idf.py size` on ESP-IDF `v5.5.6`:

| Metric | `conventional_baseline` | `baseline_sensors` (USOS + Wi-Fi + MQTT) | Delta (Total Stack) |
|---|---:|---:|---:|
| **App `.bin` Size** | `163,568 B` (`0x27ef0`) | `940,032 B` (`0xe5800`) | `+776,464 B` |
| **Flash Code (`.text`)** | `62,170 B` | `687,278 B` | `+625,108 B` |
| **Flash Data (`.rodata` + `.appdesc`)** | `37,236 B` | `133,880 B` | `+96,644 B` |
| **IRAM** | `53,723 B` (`40.99%`) | `101,359 B` (`77.33%`) | `+47,636 B` |
| **DRAM (`.data` + `.bss`)** | `13,436 B` (`7.43%`) | `79,840 B` (`44.17%`) | `+66,404 B` |
| **USOS Core Static RAM (`USOS_OBS ram=`)** | `0 B` | `10,315 B` | `+10,315 B` |
| **USOS + Telemetry Static RAM (`usos_ram`)** | `0 B` | `42.2 KB` (`~43.2 KB`) | `+42.2 KB` |

> **Separation of Overhead:** Core USOS middleware (Stages 2–6) uses only **`10,315 B`** static RAM. The additional `~32 KB` static RAM in `usos_ram` is owned by the Stage 7 telemetry ring (`32` fixed `usos_tel_event_t` slots), `usos_tel_task` (`4,096 B` static stack + TCB), and bounded JSON serialization buffers (`1,536 B` × 2). The remaining Flash (`~625 KB` `.text`) and DRAM (`~23 KB`) delta comes from ESP-IDF's `esp_wifi`, `lwip`, `mbedtls`, `wpa_supplicant`, and `mqtt` networking stack.

### 3.2 CPU, Fault Latency, Recovery Time & Adaptive Savings (`PRF-003`–`PRF-006`)

Measured from the `138.8 s` Wokwi `usos_baseline_sensors` run and `43 s` `conventional_baseline` run:

| Req ID | Metric | Measured Result | Evidence Source |
|---|---|---|---|
| **PRF-001** | **USOS Static RAM Footprint** | `10,315 B` (Core) / `42.2 KB` (Core + Telemetry) | `USOS_OBS` log & NOC Runtime tab (`usos_ram`) |
| **PRF-002** | **USOS Flash Footprint** | `940,032 B` total `.bin` (`+776,464 B` vs. conventional incl. Wi-Fi/TLS/MQTT) | `idf.py -C examples/baseline_sensors size` |
| **PRF-003** | **USOS CPU Overhead** | `0.4%` (`usos_task`), `0.5%` (`usos_tel_task`), `0.3%` (`mqtt_task`); `1.7%–5.0%` total steady-state vs. `0%` conventional | NOC Runtime Task Table & `USOS_OBS` logs |
| **PRF-004** | **Fault Detection Latency** | `2,023 ms` from `USOS: Initialized` (`I (1903)`) to `bmp_env` `COMM_FAILURE` (`I (3926)`) after 3 consecutive failed reads | Wokwi serial log (`I (1903)` → `I (3926)`) |
| **PRF-005** | **Recovery Execution Time** | `5,061 ms` bounded escalation (`RETRY 1..3 → REINIT_DRIVER → RESET_HW → VERIFY_FAILED → ISOLATED`) | Wokwi serial log (`I (4742)` → `I (9803)`) |
| **PRF-006** | **Adaptive Resource Savings** | `dht_main` backed off `2000 → 7627 ms` (**up to `73.8%` read reduction**); `ldr_light` `1000 → 3812 ms` (**up to `73.8%` reduction**); `ultrasonic` fixed at `500 ms` (`0%`) | Wokwi serial log & NOC Adaptive trace |

---

## 4. Telemetry-Specific Overhead & Queue Metrics

Observed directly from the Wokwi `138.8 s` run and the NOC **Runtime** panel:

| Telemetry Metric | Measured Value |
|---|---|
| **Telemetry Queue Capacity** | `32` events (`CONFIG_USOS_TEL_QUEUE_LEN`) |
| **Telemetry Queue High-Water Mark (`tel_q hwm`)** | `20` events (`62.5%` peak utilization) |
| **Periodic Events Coalesced (`p_coal`)** | `6` |
| **Periodic / Critical Events Dropped** | `0` (`tel_p_drop = 0`, `tel_c_drop = 0`) |
| **Observation Queue Drops (`obs_q drops`)** | `0` (`peak = 0`) |
| **JSON Serialization Buffer (`CONFIG_USOS_TEL_JSON_BUF_SIZE`)** | `1,536 B` static (zero `malloc`) |
| **MQTT Publish Period (`CONFIG_USOS_TEL_PUBLISH_PERIOD_MS`)** | `2,000 ms` |
| **`usos_tel_task` Stack / Remaining HWM** | `4,096 B` allocated / `740 B` minimum free HWM |
| **`usos_tel_task` CPU Utilization** | `0.5%` |
| **`mqtt_task` CPU / Stack HWM** | `0.3%` / `4,388 B` |
| **Steady-State Free Heap (with Wi-Fi + MQTT)** | `122.0 KB – 127.7 KB` (`min = 112.3 KB`) |

---

## 5. End-to-End Validation Evidence

| Layer | Validation Scope | Status |
|---|---|---|
| **Host Unit Tests (`test_stage2`–`test_stage7`)** | Queue coalescing, critical-event prioritization, JSON bounds, disconnect isolation, reconnect flush | **PASS (`6/6` CTest suites, `-std=c11 -Wall -Wextra -Werror`)** |
| **Backend & E2E Tests (`test_backend.py`, `test_e2e_pipeline.py`)** | C-serialized JSON → FastAPI Pydantic → DB persistence, deduplication, REST filters, `WS /ws/live` | **PASS (`5/5` pytest tests in `2.77 s`)** |
| **Frontend Build & Tests (`npm run build`, `npm test`)** | TypeScript build, Vitest REST hydration, live WS update, offline/error state rendering | **PASS (`2/2` Vitest tests, Vite production bundle built)** |
| **Wokwi + HiveMQ + PostgreSQL + FastAPI + React NOC** | Live `138.8 s` simulation with real `DHT22`, `HC-SR04`, `LDR` slider changes + `BMP280` fault/isolation | **PASS (`Wokwi Simulation Validated`)** |
| **Physical ESP32 Hardware** | Bench testing on physical ESP32 + wired sensors | **PENDING (`Physical Hardware Validation Pending`)** |

---

## 6. Known Limitations & Observations

1. **No Virtual BMP280 in Wokwi:** Wokwi lacks a built-in BMP280 component, so `bmp_env` genuinely triggers I2C `COMM_FAILURE` / `BUS_NACK` and transitions to `ISOLATED` after `5,061 ms`, validating the Stage 4/5/7 fault-to-dashboard pipeline while leaving live BMP280 pressure readings for physical hardware.
2. **Stuck-Value Alerts on Stationary Virtual Sensors:** When Wokwi sliders are left untouched for 4+ consecutive samples, Stage 4 classifies `STUCK_VALUE` (`sev=WARNING`), which lowers system health (`74/100`) and triggers `DIAGNOSTIC` mode (`DEGRADED_HEALTH` / `RECENT_FAULTS`) as designed.
3. **`usos_tel_task` Stack Margin:** Observed `740 B` remaining stack HWM on `4,096 B` stack (`81.9%` peak usage). Increasing `CONFIG_USOS_TEL_TASK_STACK_SIZE` to `5120` or `6144` bytes is recommended before adding TLS (`mqtts://`) in production.
4. **Physical Hardware Timing:** Electrical timing, real I2C pull-up behavior, and 5V→3.3V HC-SR04 level-shifting remain `Physical Hardware Validation Pending`.
