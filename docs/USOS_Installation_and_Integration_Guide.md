# USOS — Installation and Integration Guide (`v1.0.0`)

**Target Audience:** Embedded C / ESP-IDF developers integrating **USOS (Universal Sensor Operating System)** into an ESP32 application for the first time.  
**Release Version:** `v1.0.0` (Phase 1 Freeze)  
**Target Platform:** ESP32 (`ESP-IDF >= 5.5.0`, tested on `v5.5.6`, FreeRTOS)

---

## 1. Introduction

**USOS (Universal Sensor Operating System)** is an **embedded reliability middleware for ESP32 applications using ESP-IDF and FreeRTOS**. It sits between your application and your physical sensors, acting as an autonomous supervisor that observes sensor health, detects faults, recovers failed drivers, adapts polling speeds, and optionally streams live telemetry.

### What problem it solves
In typical multi-sensor firmware, developers must manually write and maintain per-sensor initialization, shared-bus locking (`I2C`, `SPI`, `ADC`), retry/timeout loops, stale-value checks, and telemetry code. When a wire loosens or a sensor freezes, the application either crashes or silently publishes bad data.

### What USOS does internally & what developers gain
- **Sensor Observation:** Tracks every read, multi-channel value (`USOS_MAX_CHANNELS = 8`), latency, and error counter.
- **Runtime & Resource Monitoring:** Tracks FreeRTOS task count, CPU utilization, free heap, stack high-water marks, and observation queue peaks/drops.
- **Health Assessment (`0–100`):** Computes an explainable 6-factor health score (`Communication`, `Value Validity`, `Latency`, `Freshness`, `Runtime`, `Memory`) across `HEALTHY`, `DEGRADED`, `FAULT`, and `RECOVERY` states.
- **Fault Detection:** Flags `COMM_FAILURE`, `TIMEOUT`, `OUT_OF_RANGE`, `STUCK_VALUE`, `MISSED_SAMPLES`, `BUS_NACK`, `BUS_UNAVAILABLE`, and `HEAP_PRESSURE`.
- **Automated Recovery:** Escalates bounded self-healing (`RETRY → REINIT_DRIVER → RESET_HW → ISOLATED`) and verifies recovery before restoring health.
- **Adaptive Sampling:** Slows down steady sensors (`STABLE_SIGNAL`) to save CPU/bus traffic and speeds up (`DIAGNOSTIC`) when health degrades—while throttling under `HEAP_PRESSURE` (`RESOURCE_CONSTRAINED`).
- **Optional Telemetry:** Streams JSON batches over MQTT to a FastAPI + PostgreSQL + React dashboard. **Local reliability works 100% offline** even if Wi-Fi or MQTT is unavailable.

### What USOS is NOT
- USOS is **not** a replacement for FreeRTOS or ESP-IDF—it runs *above* FreeRTOS.
- USOS is **not** a multi-architecture library for Arduino, STM32, or Raspberry Pi Pico in `v1.0.0` (ESP32 + ESP-IDF + FreeRTOS only).

---

## 2. Platform and System Requirements

| Requirement | Building Firmware | Wokwi Simulation | Physical Deployment |
|---|---|---|---|
| **Microcontroller** | ESP32 (`esp32` target) | Virtual ESP32 (`board-esp32-devkit-c-v4`) | Physical ESP32 DevKit / WROOM-32 |
| **ESP-IDF Version** | `>= 5.5.0` (verified on **`v5.5.6`**) | Built with ESP-IDF `v5.5.6` | Flashed via `idf.py flash` |
| **RTOS** | FreeRTOS (bundled in ESP-IDF) | FreeRTOS (bundled) | FreeRTOS (bundled) |
| **Operating System** | Windows 10/11 (primary), Linux, or macOS | Windows / Linux / macOS | — |
| **Required Tools** | `idf.py`, CMake `>= 3.16`, Ninja, `xtensa-esp32-elf-gcc` | VS Code + Wokwi for VS Code extension | USB-UART cable + ESP32 drivers |
| **Optional Software** | — | — | Mosquitto/HiveMQ MQTT broker, PostgreSQL, FastAPI, Node.js (for NOC dashboard) |
| **Hardware** | None | None | Sensors + breadboard + jumper wires (5 V→3.3 V level shifting for 5 V echo pins like HC-SR04) |

---

## 3. Understanding the USOS Package (`USOS-v1.0.0.zip`)

`USOS-v1.0.0.zip` packages **only** the self-contained ESP-IDF component (no `.git/`, `build/`, `managed_components/`, or test outputs):

```text
USOS-v1.0.0/
├── CMakeLists.txt           # Component registration + -Wl,--wrap=app_main + cmake helper include
├── idf_component.yml        # ESP-IDF component manifest (version 1.0.0, target esp32, idf >= 5.5.0)
├── Kconfig                  # menuconfig options (CONFIG_USOS_*)
├── LICENSE                  # MIT License
├── README.md                # Product overview
├── RELEASE_NOTES.md         # Release notes & known limitations
├── cmake/
│   └── usos_cmake_helpers.cmake  # usos_register_adapter() macro & wrapper generator
├── include/                 # Public headers (usos.h, usos_types.h, usos_observation.h, etc.)
├── src/                     # Internal USOS core (registry, observation, reliability, recovery, adaptive, telemetry)
├── drivers/                 # USOS-owned sensor drivers (15 ESP32 drivers + Tier-2 adapters)
├── platform/                # ESP32 & common Platform Abstraction Layer (PAL)
└── docs/                    # Installation/Integration/Supported Platforms guides
```

- **Files you interact with:** `include/usos.h` (and optionally `include/usos_observation.h`, `include/usos_registry.h`), `Kconfig` (via `idf.py menuconfig` or `sdkconfig.defaults`), and `usos_register_adapter(...)` from `cmake/usos_cmake_helpers.cmake`.
- **Internal to USOS:** `src/`, `drivers/`, and `platform/` are compiled automatically into `libUSOS.a`—never copy or modify them inside your `main/` folder.

---

## 4. Downloading and Installing USOS

1. **Obtain the archive:** Download `USOS-v1.0.0.zip` (located at `dist/USOS-v1.0.0.zip` in the release).
2. **Extract directly into `components/USOS/`:** Create `MyApplication/components/USOS/` and extract the **contents** of `USOS-v1.0.0.zip` into it.
3. **Verify the directory layout (avoid double-nested `components/USOS/USOS-v1.0.0/`):**

```text
MyApplication/
├── CMakeLists.txt
├── sdkconfig.defaults
├── components/
│   └── USOS/
│       ├── CMakeLists.txt      <-- Must sit directly inside components/USOS/
│       ├── idf_component.yml
│       ├── Kconfig
│       ├── cmake/
│       ├── drivers/
│       ├── include/
│       ├── platform/
│       └── src/
└── main/
    ├── CMakeLists.txt
    └── main.c
```

4. **How ESP-IDF discovers USOS:** ESP-IDF automatically discovers any valid component placed under `<project>/components/<name>/`.
5. **Alternative placement (`EXTRA_COMPONENT_DIRS`):** If you extract USOS outside `components/` (e.g., `../shared/USOS`), add `set(EXTRA_COMPONENT_DIRS "../shared/USOS")` in your project-level `CMakeLists.txt` *before* `include($ENV{IDF_PATH}/tools/cmake/project.cmake)`.

---

## 5. Configuring the ESP-IDF Application

### Project-level `CMakeLists.txt`
```cmake
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(my_usos_app)
```

### Main component `main/CMakeLists.txt`
```cmake
idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES USOS freertos
)

usos_register_adapter(TARGET ${COMPONENT_LIB})
```

**Why `usos_register_adapter(TARGET ${COMPONENT_LIB})` is required:**
It automatically sets `USOS_CMAKE_ADAPTER_REGISTERED=1`, propagates `-Wl,--wrap=app_main` to the final executable, and—when `WRAP_SYMBOLS` are provided for custom C drivers—generates `__wrap_*` / `__real_*` glue inside `build/usos_gen/`. You **never** write wrapper files or `--wrap` flags manually.

### Recommended `sdkconfig.defaults`
```ini
CONFIG_FREERTOS_USE_TRACE_FACILITY=y
CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS=y
CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER=y
CONFIG_USOS_MAX_TRACKED_TASKS=24
CONFIG_USOS_ENABLE_TELEMETRY=n
```

---

## 6. First USOS Application

Below is the verified minimal application from `USOS_External_Validation/main/main.c` using four Wokwi-verified sensors:

```c
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"

/* 1. Declarative USOS configuration (USOS owns drivers & polling) */
USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-external-zip-app",
    .sensors = {
        USOS_SENSOR_DHT22("dht22_ext",   .address_or_pin = 4,  .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_BMP180("bmp180_ext", .bus_port = 0, .address_or_pin = 0x77, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true),
        USOS_SENSOR_LDR("ldr_ext",       .address_or_pin = 34, .min_rate_ms = 1000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_PUSHBUTTON("btn_ext",.address_or_pin = 26, .required_rate_ms = 500, .adaptive_allowed = false)
    }
);

/* 2. Ordinary application logic (no USOS init or driver calls needed) */
void app_main(void)
{
    uint32_t heartbeat = 0;
    while (1) {
        heartbeat++;
        if ((heartbeat % 5U) == 0U) {
            printf("[APP] External app heartbeat=%lu\n", (unsigned long)heartbeat);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

- **USOS Configuration:** `#include "usos.h"` + `USOS_ADAPTER(...)` declares the board, device ID, and up to `USOS_MAX_SENSORS` (`16` by default, configurable up to `32`) sensors.
- **Application Logic:** `app_main()` contains only your business logic—USOS initializes and polls all 4 sensors in the background.

---

## 7. Understanding `USOS_ADAPTER(...)`

`USOS_ADAPTER(...)` defines `const usos_adapter_config_t __usos_adapter_config`:

| Top-Level Field | Type | Description |
|---|---|---|
| `.board` | `usos_board_type_t` | Target board (e.g., `USOS_BOARD_ESP32`) |
| `.device_id` | `const char *` | Unique device identifier (used in logs & MQTT topics `usos/<device_id>/*`) |
| `.sensors` | `usos_sensor_config_t[USOS_MAX_SENSORS]` | Array of `USOS_SENSOR_*` entries |

### Per-Sensor Fields (`usos_sensor_config_t`)

| Field | Description |
|---|---|
| `id` (1st macro arg) | Unique string identifier (e.g., `"dht22_main"`) — supports multiple instances of the same model |
| `.bus_port` | Hardware bus port (e.g., `0` for `I2C0`, `1` for `SPI2`) |
| `.address_or_pin` | Primary GPIO pin (e.g., `4`, `34`) or 7-bit I2C address (e.g., `0x77`, `0x68`) or SPI CS pin (`5`) |
| `.echo_or_aux_pin` | Secondary pin (e.g., HC-SR04 `ECHO` pin `17`, Joystick `HORZ` pin `39`, MFRC522 `RST` pin `14`) |
| `.min_rate_ms` / `.max_rate_ms` | Adaptive polling bounds (fastest / slowest interval in ms) when `.adaptive_allowed = true` |
| `.required_rate_ms` | Fixed polling interval (ms) when `.adaptive_allowed = false` |
| `.adaptive_allowed` | `true` = dynamic adaptive scaling; `false` = fixed-rate schedule |
| `.cache_enabled` | Opt-in caching (`false` by default = pass-through) |
| `.wrapped_symbol` | Optional Tier-1 C function name for `--wrap` interception of external drivers |

---

## 8. How USOS Works Internally After Integration

```mermaid
flowchart LR
    BOOT["ESP32 Boot"] --> WRAP["__wrap_app_main()"]
    WRAP --> INIT["Init Registry, Observation, Health, Recovery, Adaptive, Telemetry & Sensors"]
    INIT --> TASK["Start FreeRTOS usos_task"]
    INIT --> APP["Call __real_app_main() (Your app_main)"]
    TASK --> POLL["Poll Due Sensors / Receive --wrap Events"]
    POLL --> OBS["Update Sensor & Runtime Stats"]
    OBS --> REL["Health Score (0–100) + Fault Detector"]
    REL --> REC["Bounded Recovery (Retry→Reinit→Reset→Isolate)"]
    REL --> ADP["Adaptive Sampling (Stable / Diagnostic / Heap Pressure)"]
    OBS --> TEL["Optional MQTT Telemetry (Non-Blocking Queue)"]
```

1. **Startup Interception:** `-Wl,--wrap=app_main` routes boot through `__wrap_app_main()` (`src/integration/usos_startup.c`), initializing all USOS engines and calling `usos_registry_init_sensors()` *before* launching `usos_task` and calling your `__real_app_main()`.
2. **Tier-2 vs. Tier-1 Dispatch:** Bundled `USOS_SENSOR_*` sensors use Tier-2 instance-based `init_fn`/`read_fn` callbacks (`drivers/adapters/usos_builtin_adapters.c`). External C drivers listed in `WRAP_SYMBOLS` use CMake-generated `__wrap_<sym>` trampolines in `build/usos_gen/usos_generated_wrappers.c`.

---

## 9. Adding and Configuring Sensors (`15/15` Bundled Drivers)

| # | Sensor | Macro | Category | Bus | Key Config Pins / Addr | Wokwi Status | Physical HW |
|---|---|---|---|---|---|---|---|
| 1 | **DHT22** | `USOS_SENSOR_DHT22` | Environmental | GPIO | `.address_or_pin = 4`, `.min_rate_ms >= 2000` | **Wokwi Verified** | Pending |
| 2 | **BMP180** | `USOS_SENSOR_BMP180` | Environmental | I2C | `.bus_port = 0`, `.address_or_pin = 0x77` (`SDA=21, SCL=22`) | **Wokwi Verified** | Pending |
| 3 | **BMP280** | `USOS_SENSOR_BMP280` | Environmental | I2C | `.bus_port = 0`, `.address_or_pin = 0x76` (`SDA=21, SCL=22`) | *Unsupported (no native part)* | Pending |
| 4 | **NTC Thermistor** | `USOS_SENSOR_NTC_THERMISTOR` | Environmental | ADC1 | `.address_or_pin = 35` (`ADC1_CH7`) | **Wokwi Verified** | Pending |
| 5 | **DS18B20** | `USOS_SENSOR_DS18B20` | Environmental | 1-Wire | `.address_or_pin = 15` (`4.7 kΩ` pull-up) | *Deferred (Stage 12)* | Pending |
| 6 | **HC-SR04** | `USOS_SENSOR_HCSR04` | Distance | GPIO | `.address_or_pin = 16` (`TRIG`), `.echo_or_aux_pin = 17` (`ECHO`) | **Wokwi Verified** | Pending |
| 7 | **PIR HC-SR501** | `USOS_SENSOR_PIR_HCSR501` | Proximity | GPIO | `.address_or_pin = 13` (`2000 ms` warmup) | **Wokwi Verified** | Pending |
| 8 | **LDR** | `USOS_SENSOR_LDR` | Optical | ADC1 | `.address_or_pin = 34` (`ADC1_CH6`) | **Wokwi Verified** | Pending |
| 9 | **MPU6050** | `USOS_SENSOR_MPU6050` | Motion/IMU | I2C | `.bus_port = 0`, `.address_or_pin = 0x68` (`7` channels) | **Wokwi Verified** | Pending |
| 10 | **MQ-2** | `USOS_SENSOR_MQ2` | Gas | ADC1 | `.address_or_pin = 33` (`ADC1_CH5`) | **Wokwi Verified** | Pending |
| 11 | **HX711** | `USOS_SENSOR_HX711` | Load | GPIO | `.address_or_pin = 16` (`DT`), `.echo_or_aux_pin = 17` (`SCK`) | *Deferred (Stage 12)* | Pending |
| 12 | **MFRC522** | `USOS_SENSOR_MFRC522` | Identification | SPI2 | `.bus_port = 1`, `.address_or_pin = 5` (`CS`), `.echo_or_aux_pin = 14` (`RST`) | **Wokwi Verified** | Pending |
| 13 | **Potentiometer** | `USOS_SENSOR_POTENTIOMETER` | General I/O | ADC1 | `.address_or_pin = 32` (`ADC1_CH4`) | **Wokwi Verified** | Pending |
| 14 | **Analog Joystick** | `USOS_SENSOR_JOYSTICK` | General I/O | ADC1+GPIO | `.address_or_pin = 36` (`VERT`), `.echo_or_aux_pin = 39` (`HORZ`), `SEL=25` | **Wokwi Verified** | Pending |
| 15 | **Pushbutton** | `USOS_SENSOR_PUSHBUTTON` | General I/O | GPIO | `.address_or_pin = 26` (active-low pull-up) | **Wokwi Verified** | Pending |

> **Wi-Fi + ADC Rule:** On ESP32, **ADC2 cannot be used when Wi-Fi is active**. Always assign analog sensors to **ADC1** pins (`GPIO 32, 33, 34, 35, 36, 39`) when telemetry is enabled.

---

## 10. Build, Flash, and Run (Windows ESP-IDF PowerShell)

1. Open **ESP-IDF 5.5 PowerShell** (or run `& C:\Espressif\Initialize-Idf.ps1 -IdfId <your-idf-id>`).
2. Navigate to your project directory and run:
   ```powershell
   idf.py set-target esp32
   idf.py menuconfig          # Optional: configure USOS options under "USOS (Universal Sensor Operating System)"
   idf.py build
   idf.py -p COM3 flash monitor
   ```
3. To clean and rebuild after changing `sdkconfig.defaults`:
   ```powershell
   idf.py fullclean
   idf.py build
   ```
4. **Expected startup output:** On boot, `[USOS]` logs sensor registration (`Initialized (N sensors registered)`), followed by periodic `[USOS_OBS]`, `[USOS_SENS]`, and your `app_main()` output.

---

## 11. Wokwi Simulation

1. Install **Wokwi for VS Code** in VS Code.
2. Add `wokwi.toml` (pointing to `build/<project>.bin` and `build/<project>.elf`) and `diagram.json` (wiring parts to matching ESP32 GPIOs).
3. Build with `idf.py build`, open `diagram.json`, press `F1` → **Wokwi: Start Simulator**.
4. Interact with virtual sliders/buttons (e.g., DHT22 temperature/humidity, Potentiometer, Pushbutton) and observe `[USOS_SENS]` updates. To test fault detection/recovery, delete a sensor wire during simulation to trigger `COMM_FAILURE` → `RETRY` → `REINIT_DRIVER` → `ISOLATED`.
5. **Note:** `BMP280` has no native Wokwi part; `DS18B20` and `HX711` are deferred from Wokwi verification.

---

## 12. Optional Telemetry and Dashboard

- **Enable/Disable:** Controlled by `CONFIG_USOS_ENABLE_TELEMETRY=y` (or `n` for local-only) in `sdkconfig.defaults` / `idf.py menuconfig`.
- **Wi-Fi & MQTT Options (`Kconfig`):**
  - `CONFIG_USOS_WIFI_SSID` (e.g., `"Wokwi-GUEST"` in Wokwi)
  - `CONFIG_USOS_WIFI_PASSWORD`
  - `CONFIG_USOS_MQTT_BROKER_URI` (e.g., `"mqtt://broker.hivemq.com:1883"`)
  - `CONFIG_USOS_TEL_PUBLISH_PERIOD_MS` (`2000` default, `500`–`60000`)
  - `CONFIG_USOS_TEL_JSON_BUF_SIZE` (`4096` default, supports `12–16` sensors)
- **Offline Autonomy:** If Wi-Fi or MQTT disconnects, `USOS_TEL` logs `MQTT disconnected (local USOS continues)` while local health scoring, fault detection, recovery, and adaptive sampling continue uninterrupted.
- **Dashboard Stack:** FastAPI + PostgreSQL + React/Vite under `dashboard/` (in the main USOS repository).

---

## 13. Understanding USOS Output

- **Log Tags:**
  - `USOS` — Startup & sensor registration count.
  - `USOS_OBS` — System health score/state, active faults, task count, CPU %, free heap, static RAM, queue depth/drops.
  - `USOS_SENS` — Per-sensor state, read/error counts, and per-channel readings/units (`(ok)` / `(inv)`).
  - `USOS_FLT` — Fault events (`STUCK_VALUE`, `MISSED_SAMPLES`, `OUT_OF_RANGE`, `COMM_FAILURE`, `BUS_NACK`, `HEAP_PRESSURE`).
  - `USOS_REC` — Recovery actions (`RETRY`, `REINIT_DRIVER`, `RESET_HW`, `ISOLATED`).
  - `USOS_ADAPT` — Interval transitions (`NORMAL`, `STABLE`, `HIGH_ACTIVITY`, `DIAGNOSTIC`, `RESOURCE_CONSTRAINED`).
  - `USOS_TEL` — MQTT connect/disconnect status.
- **Health States:** `HEALTHY` (normal), `DEGRADED` (warning/score < 80, e.g., `STUCK_VALUE`), `FAULT` (critical/comm error or score < 50), `RECOVERY` (active self-healing).

---

## 14. Troubleshooting

| Issue | Likely Cause | How to Diagnose | Corrective Action |
|---|---|---|---|
| **USOS component not detected** | Extracted into nested `components/USOS/USOS-v1.0.0/` | Check `components/USOS/CMakeLists.txt` exists | Move files up one level or set `EXTRA_COMPONENT_DIRS` |
| **`usos.h: No such file`** | Missing `REQUIRES USOS` in `main/CMakeLists.txt` | Check `idf_component_register(...)` | Add `REQUIRES USOS freertos` |
| **Wrapper / `app_main` not wrapped** | Missing `usos_register_adapter(TARGET ${COMPONENT_LIB})` | Check build log for `--wrap=app_main` | Call `usos_register_adapter(TARGET ${COMPONENT_LIB})` |
| **Undefined `__real_*` symbol** | Symbol listed in `WRAP_SYMBOLS` is not compiled/linked | Linker error `undefined reference to __real_<sym>` | Ensure the C driver `.c` file is in `SRCS` |
| **ADC sensor returns error w/ Wi-Fi** | Sensor assigned to ADC2 pin | `USOS_PAL_ERR_UNSUPPORTED` (`-2`) | Move sensor to an **ADC1** pin (`32, 33, 34, 35, 36, 39`) |
| **Stationary sensor shows `DEGRADED`** | Identical consecutive readings trigger `STUCK_VALUE` | Check `[USOS_FLT] fault=STUCK_VALUE` | Expected for frozen analog inputs; move Wokwi slider to clear |
| **MQTT won't connect** | Empty SSID/broker URI or offline network | Check `USOS_TEL` logs | Set `CONFIG_USOS_WIFI_SSID` and `CONFIG_USOS_MQTT_BROKER_URI` |

---

## 15. Integration Limitations and Important Notes

- **ESP32-Only:** `v1.0.0` targets ESP32 (ESP-IDF + FreeRTOS) only.
- **Linker `--wrap` Scope:** Cannot intercept `static inline` functions, macros, or calls within the same translation unit if inlined; C++ mangled symbols require `extern "C"`. Use Tier-2 `USOS_SENSOR_*` descriptors for multi-instance sensors.
- **Physical Hardware Status:** All runtime checks to date are Wokwi-simulated; **physical ESP32 hardware validation is pending (Phase 4-2)**.
- **Resource Footprint:** Core USOS uses `~16 KB` static RAM and `+28 KB` Flash; enabling Wi-Fi + MQTT adds ESP-IDF's networking stack (`~180–218 KB` heap, `~730 KB` Flash).

---

## 16. Complete Integration Checklist

- [ ] Extracted `USOS-v1.0.0.zip` directly into `components/USOS/` (`CMakeLists.txt` at root).
- [ ] Added `REQUIRES USOS freertos` and `usos_register_adapter(TARGET ${COMPONENT_LIB})` in `main/CMakeLists.txt`.
- [ ] Added FreeRTOS runtime stats settings to `sdkconfig.defaults`.
- [ ] Included `#include "usos.h"` and declared `USOS_ADAPTER(...)` in `main/main.c` (ADC sensors on ADC1 pins if Wi-Fi is enabled).
- [ ] Ran `idf.py set-target esp32` and `idf.py build` with `0` errors.
- [ ] Verified startup logs (`[USOS]`, `[USOS_OBS]`, `[USOS_SENS]`) on serial monitor / Wokwi.

---

## 17. Further Documentation

- [README.md](../README.md) — Product overview, 12-sensor demo & benchmark summary
- [ARCHITECTURE.md](../ARCHITECTURE.md) — System architecture & design principles
- [SRS.md](../SRS.md) — Software Requirements Specification
- [ROADMAP.md](../ROADMAP.md) — Phase 4-1 & Phase 4-2 roadmap
- [RELEASE_NOTES.md](../RELEASE_NOTES.md) — `v1.0.0` release notes
- [Supported_Platforms.md](Supported_Platforms.md) — Platform & sensor support matrix
- [USOS_Distribution_Validation_Report.md](testing/USOS_Distribution_Validation_Report.md) — External ZIP build validation report
- [PHASE1_COMPARISON_REPORT.md](PHASE1_COMPARISON_REPORT.md) — Without USOS vs. With USOS benchmark
