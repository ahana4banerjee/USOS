# USOS — Universal Sensor Operating System

> **B.Tech Major Project (2-Semester Plan: Phase 4-1 & Phase 4-2)**  
> **Current Status:** **Phase 4-1 (Stages 1–14) is COMPLETE, PACKAGED & FROZEN**, demonstrated end-to-end by our 12-sensor application ([examples/usos_complete_demo](examples/usos_complete_demo/main/main.c)) with live MQTT telemetry and NOC dashboard. **Physical Hardware Validation** is scheduled for **Phase 4-2**.

---

## Distribution & Release (`v1.0.0`)

USOS is packaged as a self-contained **ESP-IDF component** (`dist/USOS-v1.0.0.zip`, `121,250 B`) that extracts directly into any ESP-IDF application's `components/USOS/` directory with zero copied drivers or manual glue code:
- **Installation & Integration:** [USOS_Installation_and_Integration_Guide.md](docs/USOS_Installation_and_Integration_Guide.md) · [Supported_Platforms.md](docs/Supported_Platforms.md)
- **Release & External Validation:** [RELEASE_NOTES.md](RELEASE_NOTES.md) · [USOS_Distribution_Validation_Report.md](docs/testing/USOS_Distribution_Validation_Report.md) (`0x3aef0` B `.bin` built independently outside the USOS repo)

---

## 1. Overview of the Project

**USOS (Universal Sensor Operating System)** is a lightweight reliability middleware layer ("smart supervisor") that sits above **FreeRTOS** on an **ESP32 microcontroller**.

Normally, when an embedded application reads multiple sensors (temperature, pressure, motion, distance, gas, light, RFID, buttons), the developer has to write and maintain separate driver code, retry loops, timeouts, bus-sharing locks, and health checks for every sensor. If a wire loosens, a sensor freezes, or the system gets busy, the app either crashes, publishes stale data, or wastes CPU polling steady sensors too often.

**USOS handles all of this automatically.** With just `#include "usos.h"` and a single declarative `USOS_ADAPTER(...)` block, USOS owns the sensor drivers, initializes shared buses (`I2C`, `SPI`, `ADC1`, `GPIO`), auto-polls all sensors in the background, scores health from `0` to `100`, detects faults, runs bounded self-healing recovery, adapts sampling rates dynamically, and streams live telemetry to a web dashboard—while continuing to protect the device **100% locally** even if Wi-Fi or the dashboard goes offline.

---

## 2. Problem Statement

In real-world embedded and IoT systems (smart environments, industrial monitoring, robotics, healthcare), multi-sensor applications face four recurring challenges:

1. **Silent Sensor Failures:** A disconnected wire, loose I2C bus, or frozen sensor often returns `0`, `NaN`, or stale values without the application noticing.
2. **Driver & Boilerplate Duplication:** Developers repeatedly write per-sensor initialization, bus locking, retry logic, timeout guards, and watchdog checks in every project.
3. **Wasted CPU & Bus Traffic:** Conventional firmware polls every sensor at a fixed rate—even when environmental readings have not changed—wasting CPU cycles and bus bandwidth.
4. **Cloud Dependency:** Many monitoring systems stall or lose visibility when Wi-Fi disconnects, instead of operating autonomously on the microcontroller.

---

## 3. Solution & Block Diagram

USOS inserts a **non-blocking reliability & abstraction layer** between the application and physical sensors, with an optional live telemetry pipeline:

```mermaid
flowchart LR
    APP["Application (main.c)<br/>#include usos.h + USOS_ADAPTER(...)"] -->|"Zero Driver Code"| REG["USOS Registry & Built-in Drivers<br/>(15 Bundled Drivers + PAL)"]
    REG -->|"Shared I2C0 / SPI2 / ADC1 / GPIO"| SENS["Physical / Virtual Sensors<br/>(12 Active Wokwi Sensors)"]
    REG -->|"Non-Blocking Events"| OBS["Observation & Health Engine<br/>(0–100 Score + Fault Detection)"]
    OBS --> REC["Self-Healing Recovery<br/>(Retry → Reinit → Reset → Isolate)"]
    OBS --> ADP["Adaptive Sampling<br/>(Slow down when steady, speed up on change)"]
    OBS -->|"Priority Queue (Works Offline)"| MQTT["MQTT Telemetry"]
    MQTT -->|"Wi-Fi"| API["FastAPI Backend + PostgreSQL"]
    API -->|"Live WebSocket + REST"| UI["React NOC Dashboard"]
```

**How it supports your application:**
- **Zero Driver Boilerplate:** Your `main.c` contains no register reads, no `i2c_new_master_bus()`, no `adc_oneshot_new_unit()`, and no manual polling loops.
- **Shared-Bus Safe:** Multiple sensors share `I2C0` (`BMP180` + `MPU6050`) and `ADC1` (`LDR` + `NTC` + `MQ-2` + `Potentiometer` + `Joystick`) through USOS's Platform Abstraction Layer (`PAL`) without resource conflicts.
- **Offline-First Reliability:** Health scoring, fault detection, recovery, and adaptive sampling run locally on FreeRTOS. Telemetry uses a bounded priority queue so critical fault/recovery events are preserved even if the network drops.

---

## 4. Key Features & Methodology

| Feature | How It Works (Simple Explanation) | Detailed Documentation |
|---|---|---|
| **Zero-Code Application Integration** | Declare sensors once in `USOS_ADAPTER(...)`. USOS owns the drivers, binds them internally, and starts automatically before `app_main()`. | [ARCHITECTURE.md](ARCHITECTURE.md), [ADR-001](docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md), [ADR-003](docs/architecture/ADR-003-Scalable-Sensor-Abstraction-and-Multi-Channel-Model.md), [API_Specification.md](docs/design/API_Specification.md) |
| **Platform Abstraction Layer (PAL)** | Isolates ESP32 hardware (`GPIO`, `ADC1`, `I2C`, `SPI`, `1-Wire`, `WDT`, `FreeRTOS`) behind portable `usos_pal_*` interfaces. | [ADR-004](docs/architecture/ADR-004-Platform-Identity-and-PAL-Architecture.md) |
| **Continuous Observation** | Tracks every sensor read, multi-channel value, latency, timeout, bus error, CPU %, free heap, and FreeRTOS task stack high-water mark. | [SRS.md](SRS.md), [Stage3_Benchmark_Report.md](docs/testing/Stage3_Benchmark_Report.md) |
| **Health Scoring (`0–100`) & Fault Detection** | Evaluates 6 weighted factors (Communication, Validity, Latency, Freshness, Runtime, Memory) and flags `COMM_FAILURE`, `TIMEOUT`, `OUT_OF_RANGE`, `STUCK_VALUE`, `MISSED_SAMPLES`, and `BUS_NACK`. | [ADR-002](docs/architecture/ADR-002-Core-Reliability-and-Telemetry-Design.md), [Stage4_Benchmark_Report.md](docs/testing/Stage4_Benchmark_Report.md) |
| **Tiered Self-Healing Recovery** | Escalates safely on communication faults: `RETRY → REINIT_DRIVER → RESET_HW → ISOLATED`, verifying recovery before restoring health. | [Stage5_Recovery_Report.md](docs/testing/Stage5_Recovery_Report.md) |
| **Adaptive Sampling** | Slows down steady sensors (`STABLE_SIGNAL`) to save CPU/bus traffic and immediately drops to diagnostic rates (`DIAGNOSTIC`) when health degrades or values change rapidly. | [Stage6_Benchmark_Report.md](docs/testing/Stage6_Benchmark_Report.md) |
| **Non-Blocking Telemetry & Live Dashboard** | Streams JSON snapshots and prioritized events over MQTT (`usos/<device_id>/*`) to a FastAPI + PostgreSQL backend and React NOC Dashboard. | [Telemetry_Specification.md](docs/design/Telemetry_Specification.md), [Stage7_Telemetry_Benchmark_Report.md](docs/testing/Stage7_Telemetry_Benchmark_Report.md) |
| **Verification & Project Journal** | Validated across host unit tests (`11/11` CTest), ESP-IDF `v5.5.6` builds, and Wokwi ESP32 simulations. | [Test_Strategy.md](docs/testing/Test_Strategy.md), [Stage12_Sensor_Verification_Report.md](docs/testing/Stage12_Sensor_Verification_Report.md), [Stage13_Scalability_Benchmark_Report.md](docs/testing/Stage13_Scalability_Benchmark_Report.md), [ROADMAP.md](ROADMAP.md), [CHANGELOG.md](CHANGELOG.md) |

---

## 5. Supported Sensors & Properties (`drivers/`)

| # | Sensor | Category / Type | Interface / Bus | Channels & Quantities | Default Pins / Address & Properties | Verification Status |
|---|---|---|---|---|---|---|
| 1 | **DHT22** | Environmental (Temp & Humidity) | GPIO (Single-Wire) | `2` (`temperature` °C, `humidity` %) | `GPIO 4` (`SDA`), internal pull-up; `min_rate ≥ 2000 ms`, Adaptive, range `-40..80 °C` | **Wokwi Verified** |
| 2 | **BMP180** | Environmental (Pressure & Temp) | I2C | `2` (`pressure` hPa, `temperature` °C) | `I2C0` (`SDA=21, SCL=22`), addr `0x77`, `400 kHz`; Adaptive, range `300..1100 hPa` | **Wokwi Verified** |
| 3 | **NTC Thermistor** | Environmental (Temperature) | ADC | `1` (`temperature` °C) | `GPIO 35` (`ADC1_CH7`), Beta `3950 K`, 10k divider; Adaptive, range `-55..150 °C` | **Wokwi Verified** |
| 4 | **HC-SR04** | Distance / Proximity | GPIO (Pulse/Echo) | `1` (`distance` cm) | `TRIG=GPIO 16`, `ECHO=GPIO 17` *(demo)*; `10 µs` trigger, Fixed `500 ms`, range `2..400 cm` | **Wokwi Verified** |
| 5 | **PIR HC-SR501** | Distance / Proximity (Motion) | GPIO (Digital) | `1` (`motion` bool) | `GPIO 13` (`OUT`); `2000 ms` warmup, Fixed `500 ms`, range `0..1` | **Wokwi Verified** |
| 6 | **LDR** | Light / Optical | ADC | `1` (`adc_raw` ADC) | `GPIO 34` (`ADC1_CH6`, `12-bit`); Adaptive, range `0..4095` | **Wokwi Verified** |
| 7 | **MPU6050** | Motion / Inertial (IMU) | I2C | `7` (`accel_x/y/z` m/s², `gyro_x/y/z` °/s, `temp` °C) | `I2C0` (`SDA=21, SCL=22`), addr `0x68`; Fixed `500 ms` *(demo)*, range `±160` | **Wokwi Verified** |
| 8 | **MQ-2** | Gas / Air Quality | ADC | `2` (`adc_raw` ADC, `voltage` V) | `GPIO 33` (`ADC1_CH5`, `12-bit`); Adaptive, range `0..4095` | **Wokwi Verified** |
| 9 | **MFRC522** | Identification (RFID) | SPI | `2` (`card_present` bool, `uid` int32) | `SPI2` (`CS=5, SCK=18, MISO=19, MOSI=23, RST=14`); Fixed `500 ms` | **Wokwi Verified** |
| 10 | **Potentiometer** | General I/O (Analog) | ADC | `2` (`adc_raw` ADC, `percent` %) | `GPIO 32` (`ADC1_CH4`, `12-bit`); Adaptive, range `0..4095` | **Wokwi Verified** |
| 11 | **Analog Joystick** | General I/O (2-Axis + Button) | ADC + GPIO | `3` (`x_axis` ADC, `y_axis` ADC, `button` bool) | `VERT=GPIO 36 (VP)`, `HORZ=GPIO 39 (VN)`, `SEL=GPIO 25` (pull-up); Fixed `500 ms` | **Wokwi Verified** |
| 12 | **Pushbutton** | General I/O (Digital) | GPIO (Digital) | `1` (`pressed` bool) | `GPIO 26` (active-low internal pull-up, `20 ms` debounce); Fixed `500 ms` | **Wokwi Verified** |

> **Hardware Note:** All runtime validations above were performed using **Wokwi's virtual ESP32 and virtual sensors** (`Physical Hardware Validation Pending`).

---

## 6. Complete 12-Sensor Application Example (`main.c`)

Our main demonstration application ([examples/usos_complete_demo/main/main.c](examples/usos_complete_demo/main/main.c)) runs **all 12 Wokwi-verified sensors simultaneously** on one ESP32 with Wi-Fi + MQTT telemetry enabled. The application code contains **zero driver or wrapper boilerplate**—it simply declares the sensors in `USOS_ADAPTER(...)` and reads USOS's observed values for clean serial display while USOS handles everything else in the background:

```c
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"
#include "usos_registry.h"
#include "usos_observation.h"

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-usos-complete-demo",
    .sensors = {
        USOS_SENSOR_DHT22("dht22_main",         .address_or_pin = 4,  .min_rate_ms = 2000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_BMP180("bmp180_main",       .bus_port = 0, .address_or_pin = 0x77, .min_rate_ms = 500, .max_rate_ms = 5000, .adaptive_allowed = true),
        USOS_SENSOR_MPU6050("mpu6050_main",     .bus_port = 0, .address_or_pin = 0x68, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_HCSR04("hcsr04_main",       .address_or_pin = 16, .echo_or_aux_pin = 17, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_PIR_HCSR501("pir_main",     .address_or_pin = 13, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_LDR("ldr_main",             .address_or_pin = 34, .min_rate_ms = 1000, .max_rate_ms = 10000, .adaptive_allowed = true),
        USOS_SENSOR_NTC_THERMISTOR("ntc_main",  .address_or_pin = 35, .min_rate_ms = 500,  .max_rate_ms = 5000,  .adaptive_allowed = true),
        USOS_SENSOR_MQ2("mq2_main",             .address_or_pin = 33, .min_rate_ms = 500,  .max_rate_ms = 5000,  .adaptive_allowed = true),
        USOS_SENSOR_POTENTIOMETER("pot_main",   .address_or_pin = 32, .min_rate_ms = 200,  .max_rate_ms = 2000,  .adaptive_allowed = true),
        USOS_SENSOR_JOYSTICK("joy_main",        .address_or_pin = 36, .echo_or_aux_pin = 39, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_MFRC522("mfrc522_main",     .bus_port = 1, .address_or_pin = 5, .echo_or_aux_pin = 14, .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_PUSHBUTTON("btn_main",      .address_or_pin = 26, .required_rate_ms = 500, .adaptive_allowed = false)
    }
);

static void print_sensor_values(void)
{
    uint8_t n = usos_registry_count();
    printf("\n=== USOS SENSOR VALUES (%u SENSORS) ===\n", (unsigned)n);
    for (uint8_t i = 0U; i < n; ++i) {
        const usos_sensor_entry_t *e = usos_registry_get(i);
        const usos_sensor_stats_t *st = usos_observation_get_sensor(i);
        if (e == NULL || e->config == NULL || st == NULL) { continue; }
        printf("  [%2u] %-14s (%-14s):", (unsigned)i, e->config->id, usos_registry_sensor_type_str(e->config->type));
        for (uint8_t c = 0U; c < e->config->channel_count && c < USOS_MAX_CHANNELS; ++c) {
            const char *cname = (e->config->channels[c].name != NULL) ? e->config->channels[c].name : "ch";
            const char *u = (e->config->channels[c].unit != NULL) ? e->config->channels[c].unit : "";
            printf(" %s=%.2f%s", cname, st->channels[c].last_value, u);
        }
        printf("\n");
    }
}

void app_main(void)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        print_sensor_values();
    }
}
```

---

## 7. Dashboard Screenshots (12-Sensor Live Demonstration)

Live captures from the **React + Vite NOC Dashboard** connected to `esp32-usos-complete-demo` over MQTT (`broker.hivemq.com`), FastAPI, and PostgreSQL:

### System Overview & Health Factor Breakdown
![USOS 12-Sensor Dashboard — Overview](docs/assets/demo_12sensors_overview.png)

### All 12 Active Sensors
![USOS 12-Sensor Dashboard — Sensors](docs/assets/demo_12sensors_sensors.png)

### FreeRTOS Runtime, Heap & Queue Monitoring
![USOS 12-Sensor Dashboard — Runtime](docs/assets/demo_12sensors_runtime.png)

### Adaptive Sampling & Interval Transitions
![USOS 12-Sensor Dashboard — Adaptive Sampling](docs/assets/demo_12sensors_adaptive.png)

---

## 8. What These Screenshots Show & How USOS Supports the Application

The live captures above demonstrate USOS operating as a complete reliability and observability supervisor for the 12-sensor application:

1. **End-to-End Live Connectivity (`Overview`):**
   - The top status bar confirms all four links are active simultaneously (`ESP32: ONLINE`, `MQTT: ONLINE`, `BACKEND: ONLINE`, `WS: ONLINE`) for device `esp32-usos-complete-demo`, with `ACTIVE SENSORS: 12` and `ACTIVE FAULTS: 0`.
   - The **Health Factor Breakdown** explains why overall system health is `87/100`: `Communication = 100`, `Memory = 100`, `Latency = 98`, `Freshness = 93`, `Value Validity = 66` (reflecting 3 stationary sensors flagged as unchanged), and `Runtime = 40`.

2. **Multi-Interface Coexistence Without Errors (`Sensors`):**
   - All **12/12 sensors** (`mpu6050_main`, `hcsr04_main`, `pir_main`, `ldr_main`, `ntc_main`, `mq2_main`, `pot_main`, `joy_main`, `mfrc522_main`, `btn_main`, `bmp180_main`, `dht22_main`) report **`Comm Quality: 100%` and `Errors: 0`**, proving that USOS's PAL cleanly shares `I2C0` (`BMP180` + `MPU6050`), `ADC1` (`LDR` + `NTC` + `MQ-2` + `Potentiometer` + `Joystick`), `SPI2` (`MFRC522`), and `GPIO` without bus contention or ADC2/Wi-Fi conflicts.
   - Boolean/digital sensors (`pir_main`, `btn_main`, `mfrc522_main`) remain `HEALTHY` (`Score: 94–97`) even when idle at `0.00`/`1.00`, while stationary continuous sensors (`mpu6050_main`, `pot_main`, `bmp180_main`) are flagged `DEGRADED` (`Score: 69–77`) until their values change.

3. **Bounded, Deterministic Resource Footprint (`Runtime`):**
   - Running all 12 sensors plus Wi-Fi and MQTT leaves **`135.5 KB` Free Heap** (`Min: 131.9 KB`) and uses **`57.7 KB` USOS Static RAM** across **`13` FreeRTOS tasks** (`usos_task` at `7.4%` CPU, `usos_tel_task` at `0.7%` CPU, `mqtt_task` at `0.4%` CPU).
   - The **Telemetry Queue** (`3 / hwm 24`) shows **`Drops: 0`** and **`Coal: 70`**, confirming that routine periodic snapshots coalesce safely in-place without dropping critical events.

4. **Autonomous Adaptive Sampling (`Adaptive`):**
   - Steady sensors automatically scale up their polling intervals (`dht22_main`: `3125 → 3906 ms`, `ldr_main`: `1562 → 1952 ms`, `mq2_main` / `ntc_main`: `781 → 976 ms`, `reason=STABLE_SIGNAL`) to save CPU and bus bandwidth.
   - As soon as `bmp180_main` enters `DEGRADED`, USOS automatically switches it to **`DIAGNOSTIC`** mode (`976 → 500 ms`, `reason=DEGRADED_HEALTH`) to inspect it faster—all with **zero adaptive logic** written in `main.c`.

---

## 9. Comparison Benchmark

Side-by-side summary of the 12-sensor application **Without USOS** ([conventional_baseline](examples/conventional_baseline/main/main.c)) vs. **With USOS** ([usos_complete_demo](examples/usos_complete_demo/main/main.c)):

| Metric | Without USOS (`conventional_baseline`) | With USOS (`usos_complete_demo`) |
|---|---|---|
| **Developer Code (`main/` LOC)** | `376` lines (`main.c` + `drivers.c` + `drivers.h`) | **`49` lines** (`main.c` only — **87% less code**) |
| **Flash Binary (`.bin`)** | `218,112 B` (`0` reliability/network) | `246,400 B` (core only) / `977,088 B` (w/ Wi-Fi + MQTT) |
| **CPU Utilization** | `0% – 5%` steady (`83%` boot) | `8.1% – 19.1%` (`~13.1%` avg w/ Wi-Fi + MQTT + 12 sensors) |
| **Free Heap** | `298,896 B` (no network) | `80,176 B – 121,148 B` steady (auto-recovered after `1,200 B` MQTT spike) |
| **DHT22 Polling** | Fixed `2000 ms` (~`30` reads / `60 s`) | **`7` reads** in `60.5 s` (`10,000 ms` `STABLE_SIGNAL` — **~76% fewer reads**) |
| **Fault & Adaptive Control** | None (`rc` only) | Active (`STUCK_VALUE`, `MISSED_SAMPLES`, `HEAP_PRESSURE`, `DIAGNOSTIC`) |
| **Offline Resilience** | N/A | **100% autonomous** (`MQTT disconnected` → local reads continue → auto-reconnected) |

Refer to [PHASE1_COMPARISON_REPORT.md](docs/PHASE1_COMPARISON_REPORT.md) for the detailed comparison.

---

## 10. Future Development (Planned Phase 4-2)

Phase 4-2 (next semester) builds physical hardware validation, ecosystem growth, cross-board portability, and advanced intelligence on top of Phase 4-1 (see [ROADMAP.md](ROADMAP.md)):

1. **Physical Hardware Verification for All Sensors:** Bench-test all bundled sensors (`DHT22`, `BMP180`, `BMP280`, `DS18B20`, `HC-SR04` with voltage divider, `PIR`, `LDR`, `NTC`, `MQ-2`, `HX711`, `MFRC522`, `MPU6050`, `Potentiometer`, `Joystick`, `Pushbutton`) on physical ESP32 hardware.
2. **Adding More Sensors:** Expand the USOS-owned `drivers/` library with additional environmental, motion, power/current, and industrial sensors.
3. **Expanding USOS for Arduino and STM32 Boards:** Implement `platform/arduino/` and `platform/stm32/` backends behind the Stage 10 Platform Abstraction Layer (`usos_pal_*`) so the same `USOS_ADAPTER(...)` application code runs across ESP32, Arduino, and STM32.
4. **Priority-Based Adaptive Management:** Keep mission-critical sensors at full speed while throttling lower-priority sensors under high CPU or low memory pressure.
5. **Cross-Component Fault Correlation:** Automatically correlate simultaneous failures on a shared bus (e.g., attributing `BMP180` + `MPU6050` failures to `I2C0` bus failure rather than isolating each sensor individually).
6. **Long-Term Backend Analytics & Advanced Dashboard:** Track multi-hour reliability KPIs (MTBF, recovery success rate, and estimated CPU/power savings).
7. **Optional TinyML Experiment (`USOS_ENABLE_TINYML`):** Evaluate lightweight on-device ML anomaly detection behind an optional compile-time flag.
8. **Formal Comparative Evaluation:** Benchmark USOS against a conventional fixed-rate system across 1 to 16 sensors on physical hardware.

---

## 11. Authors

- **Ahana Banerjee**
- **G. Abhinikshith**
- **Krishna Aditya**
- **G. Deepak**

B.Tech 4th Year ECE IDP
