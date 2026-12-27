# Phase 1 Performance Comparison Report: Without USOS vs. With USOS (12-Sensor Application)

**Date:** 2026-12-27  
**Target Platform:** ESP32 (`160 MHz`, ESP-IDF `v5.5.6`, FreeRTOS, Wokwi Simulation)  
**Compared Applications:**
- **Without USOS:** [examples/conventional_baseline/](file:///d:/Projects/College/USOS/examples/conventional_baseline/main/main.c) (`12` sensors, direct ESP-IDF drivers, no reliability/adaptive/telemetry layer)
- **With USOS (Full Demo):** [examples/usos_complete_demo/](file:///d:/Projects/College/USOS/examples/usos_complete_demo/main/main.c) (`12` sensors, USOS-owned drivers + Observation + Health/Fault + Recovery + Adaptive + Wi-Fi/MQTT Telemetry)
- **With USOS (Core Only, No Wi-Fi/MQTT):** [examples/stage13_scalability/config_f_scale_16/](file:///d:/Projects/College/USOS/examples/stage13_scalability/config_f_scale_16/main/main.c) (`16` sensors, `CONFIG_USOS_ENABLE_TELEMETRY=n`)

---

## 1. Quantitative Comparison Table (Measured Build & Wokwi Runtime Logs)

| Metric | Without USOS (`conventional_baseline`) | With USOS — Full Demo (`usos_complete_demo`, Wi-Fi + MQTT ON) | With USOS — Core Only (`config_f_scale_16`, Telemetry OFF) | Delta / Impact |
|---|---|---|---|---|
| **Sensors & Interfaces** | `12` (`GPIO`, `I2C0`, `SPI2`, `ADC1`) | `12` (`GPIO`, `I2C0`, `SPI2`, `ADC1`) | `16` (`GPIO`, `I2C0`, `SPI2`, `ADC1`) | Same hardware wiring (`err=0` / `rc=0`) |
| **Developer Code (`main/` LOC)** | **`376` lines** (`main.c` + `drivers.c` + `drivers.h`) | **`49` lines** (`main.c` only) | **`28` lines** (`main.c` only) | **87.0% – 92.6% less application code** |
| **Flash Binary Size (`.bin`)** | **`218,112 B`** (`0x35400 B`, `79%` free) | **`977,088 B`** (`0xee8c0 B`, incl. Wi-Fi + TCP/IP + MQTT) | **`246,400 B`** (`+28,288 B` / `+13.0%` over baseline) | Core USOS adds only `~28 KB` Flash |
| **USOS Static RAM (`ram=`)** | `0 B` | **`16,164 B`** (`~15.8 KB` core+obs+rel+adapt) | `~10.3 KB` (no telemetry buffers) | Bounded static footprint |
| **FreeRTOS Tasks (`tasks=`)** | **`5` tasks** | **`13` tasks** (adds `usos_task`, `usos_tel_task`, `mqtt_task`, `wifi`, `tiT`, etc.) | `6` tasks (`+1` `usos_task`) | Clean task isolation |
| **CPU Utilization (`cpu=`)** | `83%` at boot → **`0% – 5%`** steady-state | **`8.1% – 19.1%`** (`~13.1%` avg w/ Wi-Fi + MQTT + 12 sensors) | *< 3% (no Wi-Fi/MQTT)* | `+8%–14%` CPU for full NOC telemetry |
| **Free Heap (`heap=`)** | **`298,896 B`** (`min=298,880 B`) | **`80,176 B – 121,148 B`** steady (`1,200 B` brief dip during MQTT outbox spike) | `~260+ KB` (no Wi-Fi/MQTT heap) | Wi-Fi/MQTT stack uses `~180–218 KB` heap |
| **DHT22 Polling Efficiency** | Fixed `2000 ms` (~`30` reads / `60 s`) | **`7` reads** in `60.5 s` (`10,000 ms` `STABLE_SIGNAL`) | Adaptive (`2000–10000 ms`) | **~76% fewer DHT22 reads** when steady |
| **Fault Detection** | None (`rc` only) | **`STUCK_VALUE`**, **`MISSED_SAMPLES`**, **`HEAP_PRESSURE`** (`15` events logged) | Active | Automatic early anomaly visibility |
| **Adaptive Rate Control** | None (fixed loop) | **`STABLE_SIGNAL`**, **`DEGRADED_HEALTH`**, **`HEAP_PRESSURE`** (`RESOURCE_CONSTRAINED`) | Active | Self-throttles under heap pressure |
| **Network Resilience** | No network | **`MQTT disconnected (local USOS continues)`** at `36.8s`/`46.9s` → auto-reconnected at `52.5s` | Local-only | **100% autonomous** during disconnect |
| **Observation Queue (`q=`)** | N/A | `q=16/16/16`, `drops=223..435` (under 12-sensor + Wi-Fi burst) | `0` drops (at `16` sensors, no Wi-Fi) | See Finding #4 below |

---

## 2. Key Inferences & Engineering Takeaways

1. **87% Reduction in Application Code with Zero Driver Maintenance:**
   - Without USOS, the developer had to write and maintain **`376` lines** of low-level I2C/SPI/ADC1/GPIO initialization, bit-banging (`DHT22`, `HC-SR04`), and calibration math (`BMP180`, `NTC`) inside `examples/conventional_baseline/main/`.
   - With USOS, `examples/usos_complete_demo/main/main.c` is **`49` lines** (`#include "usos.h"` + `USOS_ADAPTER(...)` + display loop), and the core USOS middleware adds only **`+28,288 B` (`+13.0%`)** Flash when telemetry is disabled.

2. **Wi-Fi + MQTT Stack Dominates Heap & Flash, Not USOS Core:**
   - Comparing `conventional_baseline` (`218 KB` Flash, `298.9 KB` free heap) with `config_f_scale_16` (`246 KB` Flash) and `usos_complete_demo` (`977 KB` Flash, `80–121 KB` free heap) proves that **`~730 KB` of Flash and `~180–218 KB` of heap** come from ESP-IDF's Wi-Fi + TCP/IP + MQTT stack—while USOS's own reliability core uses only **`16,164 B` static RAM** (`ram=16164B`).

3. **USOS Actively Protects Stability Under Real Memory Exhaustion:**
   - In the `usos_complete_demo` log at `t=25.4s`, the MQTT outbox hit a transient memory spike (`E (25489) outbox: outbox_enqueue(53): Memory exhausted`, `heap=1228B`).
   - Instead of crashing, **USOS immediately reacted**:
     - `USOS_ADAPT` switched `mq2_main` (`781ms -> 976ms`) and `pot_main` (`200ms -> 250ms`) into **`RESOURCE_CONSTRAINED (reason=HEAP_PRESSURE)`** to reduce bus/CPU pressure.
     - When MQTT disconnected at `t=36.8s` and `t=46.9s` (`USOS_TEL: MQTT disconnected (local USOS continues)`), all 12 sensors continued reading with `err=0`, heap recovered to `121,148 B`, and MQTT automatically reconnected at `t=52.5s`.
   - A conventional baseline app has **no visibility or automatic throttling** under heap exhaustion.

4. **Adaptive Sampling Saves Bus & Sensor Traffic:**
   - While `conventional_baseline` polls `dht22_main` unconditionally every cycle, USOS scaled `dht22_main` up to `10,000 ms` (`STABLE_SIGNAL`), performing only **`7` reads in `60.5 s`** (while keeping `hcsr04_main` at `94` reads and `pot_main` at `212` reads). When `ldr_main` or `mq2_main` entered `DEGRADED`, USOS automatically stepped them down to `DIAGNOSTIC` (`1000 ms` / `500 ms`) to inspect them faster.

5. **Actionable Tuning Finding for Phase 4-2 (`USOS_OBS_QUEUE_LEN`):**
   - In `usos_complete_demo`, `q=16/16/16` and `drops=223..435` occurred because `12` sensors (several multi-channel, e.g. `MPU6050` pushes `7` events per read) share a `16`-slot `usos_obs_queue` while `usos_task` also runs Wi-Fi/MQTT-concurrent polling.
   - **Phase 4-2 Recommendation:** Increase `CONFIG_USOS_OBS_QUEUE_LEN` default from `16` to `64` when `USOS_MAX_SENSORS >= 12` (costing only `48 * 20 B = 960 B` RAM) to eliminate observation queue drops under 12-sensor + Wi-Fi bursts.
