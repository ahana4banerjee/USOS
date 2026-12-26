# USOS — Universal Sensor Operating System

> **B.Tech Major Project (2-Semester Plan: Phase 4-1 & Phase 4-2)**  
> **Current Status:** **Phase 4-1 Core (Stages 1–8) is COMPLETE & Wokwi Validated.** Phase 4-1 is now being extended with **Stages 9–14 (`PLANNED`)** for scalable multi-channel sensors, clean ESP32 platform abstraction, and 15+ Wokwi sensors. **Physical Hardware Validation Pending** (scheduled for Phase 2 / Phase 4-2).

---

## 1. Overview of the Project

**USOS (Universal Sensor Operating System)** is a lightweight software layer ("smart supervisor") that sits inside an **ESP32 microcontroller** running **FreeRTOS**.

Normally, when an IoT device reads sensors (like temperature, pressure, distance, or light), the developer's app just asks each sensor for a number and hopes everything works. If a wire comes loose, a sensor freezes on the same number, or the device runs low on memory, a normal app either crashes, sends wrong numbers, or wastes battery/CPU checking steady sensors too often.

**USOS solves this automatically without forcing the developer to rewrite their sensor code.** It watches every sensor in the background, scores system health from `0` to `100`, detects faults early, tries safe automatic recovery steps, adjusts how often sensors are checked, and streams live status to a web dashboard—while still working 100% locally even if Wi-Fi or the internet goes down.

---

## 2. Problem Statement

In real-world embedded and IoT projects (smart homes, agriculture, healthcare, industrial monitoring), sensor systems face four common problems:

1. **Silent Sensor Failures:** A disconnected wire, loose I2C bus, or frozen sensor often returns `0`, `NaN`, or the same stale number without anyone noticing.
2. **Repeated Boilerplate Code:** Developers have to manually write retry loops, timeouts, error logs, and watchdog checks for every single sensor in every project.
3. **Wasted Power & CPU:** Conventional devices read every sensor at a fixed speed—even when temperature or light hasn't changed for hours—wasting CPU time and bus traffic.
4. **Cloud Dependency:** Many dashboards stop working or block the device when Wi-Fi disconnects, instead of letting the microcontroller heal itself locally.

---

## 3. Solution & Block Diagram

USOS adds a **non-blocking reliability layer** between the user's application and the sensor hardware, plus an optional live web dashboard:

```mermaid
flowchart LR
    APP["Your Sensor App<br/>(main.c — Unchanged)"] -->|"Calls DHT_Read(), etc."| WRAP["USOS Auto-Wrapper<br/>(Zero Boilerplate)"]
    WRAP -->|"Actual Hardware Read"| SENS["Sensors<br/>(DHT22, BMP280, HC-SR04, LDR)"]
    WRAP -->|"Non-Blocking Events"| OBS["Observation & Health Engine<br/>(Score 0–100 + Faults)"]
    OBS --> REC["Self-Healing Recovery<br/>(Retry → Reinit → Reset → Isolate)"]
    OBS --> ADP["Adaptive Sampling<br/>(Slow down when steady, speed up on change)"]
    OBS -->|"Bounded Queue (Works Offline)"| MQTT["MQTT Telemetry"]
    MQTT -->|"Wi-Fi"| API["FastAPI Backend + PostgreSQL"]
    API -->|"Live WebSocket + REST"| UI["React NOC Dashboard"]
```

**How it works in plain terms:**
- **Zero App Rewrite:** You keep your normal sensor calls (`DHT_Read`, `BMP280_ReadPressure`, etc.). USOS automatically intercepts them at compile/link time.
- **Always Safe Offline:** Everything important (health checks, fault detection, recovery, adaptive speed) runs **locally on the ESP32**. If Wi-Fi or the server goes offline, USOS keeps protecting the device and saves critical fault alerts in a fixed-size queue until the connection returns.

---

## 4. Key Features & Methodology

| Feature | How It Works (Simple Explanation) | Detailed Documentation |
|---|---|---|
| **Zero-Boilerplate Integration** | Add `#include "usos.h"` and one `USOS_ADAPTER(...)` block. CMake automatically generates the wrapper code. | [Architecture.md](Architecture.md), [ADR-001](docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md), [ADR-003](docs/architecture/ADR-003-Scalable-Sensor-Abstraction-and-Multi-Channel-Model.md), [ADR-004](docs/architecture/ADR-004-Platform-Identity-and-PAL-Architecture.md), [API_Specification.md](docs/design/API_Specification.md) |
| **Continuous Observation** | Tracks every sensor read, latency, timeout, bus error, CPU %, free memory (heap), and FreeRTOS task stack space. | [SRS.md](SRS.md), [Stage3_Benchmark_Report.md](docs/testing/Stage3_Benchmark_Report.md) |
| **Health Scoring (`0–100`) & Fault Detection** | Calculates an explainable health score using 6 factors (Communication, Validity, Latency, Freshness, Runtime, Memory) and flags faults like `COMM_FAILURE`, `TIMEOUT`, `OUT_OF_RANGE`, `STUCK_VALUE`, and `BUS_NACK`. | [ADR-002](docs/architecture/ADR-002-Core-Reliability-and-Telemetry-Design.md), [Stage4_Benchmark_Report.md](docs/testing/Stage4_Benchmark_Report.md) |
| **Tiered Self-Healing Recovery** | Escalates safely step-by-step: `RETRY → REINIT_DRIVER → RESET_HW → ISOLATED`, then verifies that the sensor actually recovered before marking it healthy. | [Stage5_Recovery_Report.md](docs/testing/Stage5_Recovery_Report.md) |
| **Adaptive Sampling** | Automatically slows down reading steady sensors (saving up to ~74–77% reads) and speeds up immediately when values change fast or health drops—while keeping fixed-rate sensors (`adaptive_allowed = false`) strictly on schedule. | [Stage6_Benchmark_Report.md](docs/testing/Stage6_Benchmark_Report.md) |
| **Non-Blocking Telemetry & Live Dashboard** | Uses a fixed-size priority queue (protects critical fault/recovery events over routine snapshots) to stream JSON batches over MQTT to a FastAPI + PostgreSQL backend and a React live dashboard. | [Telemetry_Specification.md](docs/design/Telemetry_Specification.md), [Stage7_Telemetry_Benchmark_Report.md](docs/testing/Stage7_Telemetry_Benchmark_Report.md) |
| **Testing & Project Journal** | Every stage is verified with host unit tests, ESP-IDF builds, and Wokwi ESP32 simulations. | [Test_Strategy.md](docs/testing/Test_Strategy.md), [Wokwi_Real_Drivers_Validation_Guide.md](docs/testing/Wokwi_Real_Drivers_Validation_Guide.md), [Roadmap.md](Roadmap.md), [CHANGELOG.md](CHANGELOG.md) |

---

## 5. Validation Metrics (Stages 1 to 8 Summary)

| Stage | What Was Built | Key Measured Result | Validation Status |
|---|---|---|---|
| **Stage 1** | Architecture, SRS & ADRs | Frozen specs (`FR`, `NFR`, `HLT`, `FLT`, `REC`, `ADP`, `TEL`, `PRF`) | Complete |
| **Stage 2** | Adapter Registry, PAL & `--wrap` Proof | `4` sensors registered; zero-crash startup before `app_main()` | Host Tested (`test_stage2`) + Wokwi Validated |
| **Stage 3** | Observation Engine | `0.4%` CPU overhead, `0` queue drops, `7,411 B` USOS static RAM | Host Tested (`test_stage3`) + Wokwi Validated |
| **Stage 4** | Health & Fault Engine | `HEALTHY → DEGRADED → FAULT → HEALTHY` hysteresis; `+0.1%` CPU | Host Tested (`test_stage4`) + Wokwi Validated |
| **Stage 5** | Recovery & Self-Healing Engine | Bounded `RETRY → REINIT → RESET → ISOLATED` (`~5.06 s` to isolate missing BMP280) | Host Tested (`test_stage5`) + Wokwi Validated |
| **Stage 6** | Adaptive Sampling Engine | **77.1%** DHT/LDR & **44.8%–80.2%** BMP transaction reduction; fixed `1000 ms` enforced | Host Tested (`test_stage6`) + Wokwi Validated |
| **Stage 7** | MQTT Telemetry, FastAPI, PostgreSQL & React UI | `10,315 B` core RAM (`42.2 KB` w/ telemetry), `0.5%` tel task CPU, `0` drops (`138.8 s` live run) | Host (`5/5` backend, `2/2` UI) + Live Wokwi Validated |
| **Stage 8** | Zero-Boilerplate CMake Wrapper Generation | **0 B** binary size overhead (`0xe5800` B); `7/7` CTest suites pass; `60.6 s` Wokwi + live UI | Host Tested (`test_stage8`) + Wokwi Validated |
| **Stage 9** | Scalable Multi-Channel Model & USOS-Owned Drivers | `USOS_MAX_SENSORS=16`, `USOS_MAX_CHANNELS=8`, Tier-2 dispatch, `drivers/` inside USOS; `8/8` CTest suites (`0.28 s`), `0xe6220` B `.bin` | Host Tested (`test_stage9`) + ESP-IDF Build Verified |
| **Stage 10** | Platform Abstraction Layer & ESP32 Identity | `usos_pal_platform.h`, `usos_pal_telemetry.h`, `platform/esp32/*`, `0` platform includes in `src/`; `9/9` CTest (`1.02 s`), `0xe6cc0` B `.bin` | Host Tested (`test_stage10`) + ESP-IDF Build Verified |
| **Stage 11** | 15-Sensor USOS Driver & Adapter Library | `15/15` drivers in `drivers/esp32/` + `drivers/adapters/`, `10/10` CTest (`1.17 s`), `0xe6e10` B `.bin` | Host Tested (`test_stage11`) + ESP-IDF Build Verified |
| **Stage 12** | Individual Sensor Wokwi Verification | `12` zero-code Wokwi examples + [Manual Verification Guide](docs/testing/Stage12_Manual_Wokwi_Verification_Guide.md) (`BMP280` HW/custom-chip; `DS18B20` & `HX711` deferred) | **Wokwi Verified (`12/12`)** |
| **Stage 13** | Multi-Sensor & 16-Sensor Scalability | `6` zero-code Wokwi configs (`A–F`) + [Benchmark Report](docs/testing/Stage13_Scalability_Benchmark_Report.md) (`224–247 KB` `.bin`, `11/11` CTest) | **Host Tested & Build Verified (`6/6`)** *(Manual Wokwi Pending)* |
| **Stage 14** *(Phase 1 Ext.)* | Component Packaging & Phase 1 Freeze | External-app zero-code acceptance test & final doc freeze | **Planned (Next)** |

### Supported Sensors & Properties (`drivers/`, `15/15` Bundled)

| # | Sensor | Category / Type | Interface / Bus | Channels & Quantities | Default Pins / Address & Properties | Verification Status |
|---|---|---|---|---|---|---|
| 1 | **DHT22** | Environmental (Temp & Humidity) | GPIO (Single-Wire) | `2` (`temperature` °C, `humidity` %) | `GPIO 4` (`SDA`), internal pull-up; `min_rate ≥ 2000 ms`, Adaptive, range `-40..80 °C` | **Wokwi Verified** |
| 2 | **BMP180** | Environmental (Pressure & Temp) | I2C | `2` (`pressure` hPa, `temperature` °C) | `I2C0` (`SDA=21, SCL=22`), addr `0x77`, `400 kHz`; Adaptive, range `300..1100 hPa` | **Wokwi Verified** |
| 3 | **BMP280** | Environmental (Pressure) | I2C | `1` (`pressure` hPa) | `I2C0` (`SDA=21, SCL=22`), addr `0x76`; Adaptive, range `300..1100 hPa` | **ESP-IDF Built** *(No native Wokwi part; HW pending)* |
| 4 | **NTC Thermistor** | Environmental (Temperature) | ADC | `1` (`temperature` °C) | `GPIO 35` (`ADC1_CH7`), Beta `3950 K`, 10k divider; Adaptive, range `-55..150 °C` | **Wokwi Verified** |
| 5 | **DS18B20** | Environmental (Temperature) | 1-Wire | `1` (`temperature` °C) | `1-Wire` GPIO + `4.7 kΩ` pull-up, CRC-8; Adaptive, range `-55..125 °C` | **ESP-IDF Built** *(Stage 12 Wokwi deferred)* |
| 6 | **HC-SR04** | Distance / Proximity | GPIO (Pulse/Echo) | `1` (`distance` cm) | `TRIG=GPIO 5`, `ECHO=GPIO 18`; `10 µs` trigger, Fixed `500 ms`, range `2..400 cm` | **Wokwi Verified** |
| 7 | **PIR HC-SR501** | Distance / Proximity (Motion) | GPIO (Digital) | `1` (`motion` bool) | `GPIO 13` (`OUT`); `2000 ms` warmup, Fixed `500 ms`, range `0..1` | **Wokwi Verified** |
| 8 | **LDR** | Light / Optical | ADC | `1` (`adc_raw` ADC) | `GPIO 34` (`ADC1_CH6`, `12-bit`); Adaptive, range `0..4095` | **Wokwi Verified** |
| 9 | **MPU6050** | Motion / Inertial (IMU) | I2C | `7` (`accel_x/y/z` m/s², `gyro_x/y/z` °/s, `temp` °C) | `I2C0` (`SDA=21, SCL=22`), addr `0x68`; Fixed `200 ms`, range `±160` | **Wokwi Verified** |
| 10 | **MQ-2** | Gas / Air Quality | ADC | `2` (`adc_raw` ADC, `voltage` V) | `GPIO 33` (`ADC1_CH5`, `12-bit`); Adaptive, range `0..4095` | **Wokwi Verified** |
| 11 | **HX711** | Load / Force | GPIO (2-Wire Bitbang) | `1` (`raw_counts` 24-bit) | `DT` + `SCK` GPIO (`24-bit` signed); range `-8388608..8388607` | **ESP-IDF Built** *(Stage 12 Wokwi deferred)* |
| 12 | **MFRC522** | Identification (RFID) | SPI | `2` (`card_present` bool, `uid` int32) | `SPI2` (`CS=5, SCK=18, MISO=19, MOSI=23, RST=22`); Fixed `500 ms` | **Wokwi Verified** |
| 13 | **Potentiometer** | General I/O (Analog) | ADC | `2` (`adc_raw` ADC, `percent` %) | `GPIO 32` (`ADC1_CH4`, `12-bit`); Adaptive, range `0..4095` | **Wokwi Verified** |
| 14 | **Analog Joystick** | General I/O (2-Axis + Button) | ADC + GPIO | `3` (`x_axis` ADC, `y_axis` ADC, `button` bool) | `VERT=GPIO 32`, `HORZ=GPIO 33`, `SEL=GPIO 25` (pull-up); Fixed `200 ms` | **Wokwi Verified** |
| 15 | **Pushbutton** | General I/O (Digital) | GPIO (Digital) | `1` (`pressed` bool) | `GPIO 26` (active-low internal pull-up, `20 ms` debounce); Fixed `100 ms` | **Wokwi Verified** |

> **Hardware Note:** All runtime validations above were performed using **Wokwi's virtual ESP32 and virtual sensors** (`Physical Hardware Validation Pending`).

---

## 6. Example of `main.c` (Adding Just Two Elements)

With Stage 9 complete, integrating USOS into an ESP-IDF sensor application requires **only `#include "usos.h"` and `USOS_ADAPTER(...)`**—USOS owns the drivers, auto-initializes, auto-polls, monitors health, recovers faults, and streams telemetry with zero driver or wrapper code in `main.c`:

```c
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usos.h"        /* 1. Include USOS */

/* 2. Declare your sensors once (USOS owns drivers & auto-polls via Tier-2) */
USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "esp32-baseline-01",
    .sensors = {
        USOS_SENSOR_DHT22("dht_main", .address_or_pin = 4,
                          .min_rate_ms = 2000, .max_rate_ms = 10000,
                          .adaptive_allowed = true),
        USOS_SENSOR_BMP280("bmp_env", .address_or_pin = 0x76,
                           .min_rate_ms = 500, .max_rate_ms = 5000,
                           .adaptive_allowed = true),
        USOS_SENSOR_HCSR04("ultrasonic", .address_or_pin = 5,
                           .echo_or_aux_pin = 18,
                           .required_rate_ms = 500, .adaptive_allowed = false),
        USOS_SENSOR_LDR("ldr_light", .address_or_pin = 34,
                        .min_rate_ms = 1000, .max_rate_ms = 10000,
                        .adaptive_allowed = true)
    }
);

void app_main(void)
{
    float temperature = 0.0f, humidity = 0.0f, pressure = 0.0f, distance = 0.0f, light = 0.0f;

    while (1) {
        /* Existing application calls remain 100% unchanged */
        DHT_Read(&temperature);
        humidity = DHT_GetLastHumidity();
        BMP280_ReadPressure(&pressure);
        HCSR04_ReadDistance(&distance);
        LDR_ReadRaw(&light);

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

See the full working example in [examples/baseline_sensors/main/main.c](examples/baseline_sensors/main/main.c) and [Stage8_Integration_Report.md](docs/testing/Stage8_Integration_Report.md).

---

## 7. Screenshots of the Dashboard

Live captures from the **React + Vite NOC Dashboard** connected to the Wokwi ESP32 simulation over MQTT, FastAPI, and PostgreSQL:

### System Overview & Health Factors
![USOS Dashboard — Overview](docs/assets/dashboard_overview.png)

### Sensor Monitoring (DHT22, HC-SR04, LDR)
![USOS Dashboard — DHT22](docs/assets/dashboard_sensors_dht22.png)
![USOS Dashboard — Ultrasonic](docs/assets/dashboard_sensors_hcsr04.png)
![USOS Dashboard — LDR](docs/assets/dashboard_sensors_ldr.png)

### FreeRTOS Runtime & Queue Monitoring
![USOS Dashboard — Runtime](docs/assets/dashboard_runtime.png)

### Fault Timeline & Self-Healing Recovery
![USOS Dashboard — Faults & Recovery](docs/assets/dashboard_faults_recovery.png)

### Adaptive Sampling & Interval Transitions
![USOS Dashboard — Adaptive Sampling](docs/assets/dashboard_adaptive.png)

---

## 8. Future Development (Planned Phase 4-2)

Phase 4-2 (next semester) builds intelligence and hardware evaluation on top of the completed Phase 4-1 core (see [Roadmap.md](Roadmap.md)):

1. **Physical ESP32 Hardware Validation:** Bench-test all 4 sensors (DHT22, BMP280, HC-SR04 with 5V→3.3V divider, LDR) on physical ESP32 hardware.
2. **Priority-Based Adaptive Management:** Keep critical sensors at full speed while throttling lower-priority sensors during high CPU or low memory pressure.
3. **Cross-Component Fault Correlation:** Automatically recognize when multiple sensors on the same bus fail together (e.g., an I2C bus fault rather than separate sensor faults).
4. **Long-Term Backend Analytics & Advanced Dashboard:** Track multi-hour reliability metrics (MTBF, recovery success rate, and estimated power/CPU savings).
5. **Optional TinyML Experiment (`USOS_ENABLE_TINYML`):** Evaluate lightweight on-device ML anomaly detection strictly behind an optional compile-time flag.
6. **Formal Comparative Evaluation:** Benchmark USOS vs. a conventional fixed-rate system across 1 to N sensors.

---

## 9. Authors

- **Ahana Banerjee**
- **G. Abhinikshith**
- **Krishna Aditya**
- **G. Deepak**

B.Tech 4th Year ECE IDP

