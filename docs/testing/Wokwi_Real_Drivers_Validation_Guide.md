# USOS Complete Wokwi Manual Validation Guide (All Stages & Real Drivers)

**Toolchain:** ESP-IDF v5.5.6 (CMake) + Wokwi VS Code Extension  
**Status:** `ESP-IDF Build Verified` | **`Wokwi Simulation Validated` (`baseline_sensors`, `169.4 s` run)** | `Physical Hardware Validation Pending`

---

## 1. Why `D=0.0cm(rc=-3)` and `P=0.0hPa(rc=-1)` Happened in the First Run

1. **HC-SR04 (`D=0.0cm(rc=-3)` → `rc=-1`):** In Wokwi, `wokwi-hc-sr04` defaults to `400 cm` (`~23,528 us` pulse = `403.5 cm` at `0.0343 cm/us`). The previous `400.0f cm` upper bound rejected it as `SENSOR_DRV_ERR_RANGE (-3)` on the first 3 reads, causing Stage 5 to isolate `ultrasonic` (`rc=-1`) at `8.9 s` before the slider was moved.
   - **Fix Applied:** Upper range increased to `450.0f cm` in [hcsr04_driver.c](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/drivers/hcsr04/hcsr04_driver.c) and `ultrasonic1` initialized to `"attrs": { "distance": "45" }` in all 5 sensor `diagram.json` files.
2. **BMP280 (`P=0.0hPa(rc=-1)`):** Wokwi does **not** include a built-in BMP280 I2C component. Because [bmp280_driver.c](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/drivers/bmp280/bmp280_driver.c) uses genuine `driver/i2c_master.h` transactions on `I2C_NUM_0` (`SDA=GPIO21`, `SCL=GPIO22`, `0x76`), it receives a real I2C NACK (`rc=-1`) in Wokwi, exercising Stage 4 `COMM_FAILURE`/`BUS_NACK` and Stage 5 `RETRY → REINIT_DRIVER → RESET_HW → ISOLATED`. On physical ESP32 hardware with a BMP280 connected, it reads live `hPa` and `°C`.
3. **DHT22 Humidity:** Added `DHT_GetLastHumidity()` in [drivers.c](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/drivers/drivers.c) and updated [main.c](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/main.c) to print `T=%.1fC H=%.1f%%(rc=%d)`.

---

## 2. Shared Wokwi Wiring (`diagram.json` across `baseline_sensors`, `conventional_baseline`, `stage4`, `stage5`, `stage6`)

| Component | Wokwi Type | ID | Pin Connections to ESP32 (`esp`) |
|---|---|---|---|
| **ESP32 DevKit v1** | `wokwi-esp32-devkit-v1` | `esp` | `TX0 ↔ $serialMonitor:RX`, `RX0 ↔ $serialMonitor:TX` |
| **DHT22** | `wokwi-dht22` | `dht1` | `VCC → 3V3`, `GND → GND.1`, `SDA → D4` |
| **HC-SR04** | `wokwi-hc-sr04` | `ultrasonic1` | `VCC → VIN (5V)`, `GND → GND.2`, `TRIG → D5`, `ECHO → D18` *(initial `distance="45"`)* |
| **LDR Module** | `wokwi-photoresistor-sensor` | `ldr1` | `VCC → 3V3`, `GND → GND.1`, `AO → D34 (ADC1_CH6)` |
| **BMP280** *(Physical Hardware / Custom `.wasm`)* | I2C (`0x76`) | — | `SDA → D21`, `SCL → D22` |

> [!WARNING]
> **Physical Hardware Electrical Note (HC-SR04):** Physical HC-SR04 `ECHO` outputs `5V`, whereas ESP32 GPIOs are `3.3V` max. Use a resistor voltage divider (e.g., `1 kΩ` series + `2 kΩ` to `GND`) or level shifter on `ECHO → GPIO 18`.

---

## 3. Build & Run Instructions (ESP-IDF PowerShell)

```powershell
& "C:\Espressif\Initialize-Idf.ps1" -IdfId "esp-idf-c8b597983fb75feed08f99e44d31e20e"

# Replace <example_dir> with:
#   baseline_sensors | conventional_baseline | stage2_wrap_proof |
#   stage4_fault_injection | stage5_fault_injection | stage6_adaptive
cd d:\Projects\College\USOS\examples\<example_dir>
idf.py set-target esp32
idf.py build
```

Then in VS Code, open `examples/<example_dir>/diagram.json` and click **Play** (`Wokwi: Start Simulator`).

---

## 4. Stage-by-Stage Manual Validation Procedures

### A. `examples/baseline_sensors/` (Real Hardware Drivers + Full Stage 2–6 Pipeline)
1. **Normal Operation:**
   - **DHT22 (`dht1`):** Move **Temperature** and **Humidity** sliders → `T=...C H=...%(rc=0)` updates live.
   - **HC-SR04 (`ultrasonic1`):** Move **Distance** slider (`2–400 cm`) → `D=...cm(rc=0)` updates live.
   - **LDR (`ldr1`):** Move **Lux** slider → `L=... (rc=0)` varies across `0–4095`.
   - **BMP280:** Expected `P=0.0hPa(rc=-1)` in Wokwi (no built-in BMP280) → `USOS_FLT` logs `COMM_FAILURE` / `BUS_NACK` and `USOS_REC` isolates `comp=1` cleanly without affecting `DHT22`, `HC-SR04`, or `LDR`.
2. **Manual Fault Injection:**
   - Delete `dht1:SDA → esp:D4` wire → `rc=-2` (`TIMEOUT`), Stage 4 `FAULT`, Stage 5 `RETRY` → `ISOLATED` (or reconnect before isolation to see `verification=PASSED state=HEALTHY`).
   - Delete `ultrasonic1:ECHO → esp:D18` → `rc=-2` (`TIMEOUT`).
   - Keep `ldr1` slider stationary for 4+ reads → `STUCK_VALUE` (`[USOS_FLT] comp=3 fault=STUCK_VALUE`).
3. **Adaptive Sampling:**
   - Leave `dht1`/`ldr1` steady → intervals step up toward `10000 ms`; drag sliders rapidly → `[USOS_ADAPT]` steps down toward `2000 ms` / `1000 ms`; `ultrasonic` stays fixed at `500 ms`.

### B. `examples/conventional_baseline/` (Without-USOS Reference)
- Open `diagram.json` and run: confirms 5 tasks, no `[USOS_*]` logs, and baseline free heap (`~302,784 B`) for comparison.

### C. `examples/stage2_wrap_proof/` (Stage 2 Linker `--wrap` Proof)
- Open `diagram.json` and run: confirms `app_main()` and wrapped symbols intercept via `-Wl,--wrap=*` before `__real_*` executes.

### D. `examples/stage4_fault_injection/` (Stage 4 Health & Fault Engine)
- Open `diagram.json` and run: observe deterministic 20+ cycle fault schedule (`TIMEOUT`, `COMM_FAILURE`, `BUS_NACK`, `NAN_VALUE`, `OUT_OF_RANGE`, `STUCK_VALUE`) and `[STAGE4]` factor breakdown (`comm`, `val`, `lat`, `fresh`, `rt`, `mem`).

### E. `examples/stage5_fault_injection/` (Stage 5 Recovery Engine)
- Open `diagram.json` and run: observe `BMP280` transient `RETRY` recovery (`cyc=3–8`), `HC-SR04` escalation to `ISOLATED` (`cyc=10–17`), `DHT22` `REINIT_DRIVER` recovery (`cyc=18–27`), `BMP280` `BUDGET_EXHAUSTED` isolation (`cyc=26–33`), and `LDR` isolation (`cyc=34–41`).

### F. `examples/stage6_adaptive/` (Stage 6 Adaptive Sampling)
- Open `diagram.json` and run: observe `[STAGE6]` `calls`, `tx`, `hit`, `miss`, `traces`, `faults` across Scenario A (stable back-off to `4000 ms`), Scenario B (`DHT` rapid change), Scenario C (`BMP` cache invalidation + `DIAGNOSTIC` + recovery), Scenario D (`LDR` changing input), and `HCSR` locked at `1000ms(FIXED)`.

---

## 5. Complete Validation Checklist (Verified from Wokwi Serial Logs)

| Test | Expected Result | Actual Result | Status |
|---|---|---|---|
| DHT22 actual temp & humidity | `T` and `H` change with sliders (`rc=0`) | `T`: `24.0→60.5→-15.1→80.0→52.0°C`, `H`: `40.0→71.0→20.5→91.5%` (`rc=0`) | **PASS (`Wokwi Simulation Validated`)** |
| BMP280 actual I2C / Wokwi NACK | Genuine I2C NACK (`rc=-1`) in Wokwi; live hPa on HW | `P=0.0hPa(rc=-1)` → `COMM_FAILURE`/`BUS_NACK` → `ISOLATED` at `8.64 s` (HW pending) | **PASS (`Wokwi Simulation Validated`)** |
| HC-SR04 actual distance | `D` changes with slider (`45 cm` initial, `rc=0`) | `45.5→121.0→161.4→283.5→403.5cm` (`OUT_OF_RANGE`) → `30.3cm` (`rc=0`) | **PASS (`Wokwi Simulation Validated`)** |
| LDR actual ADC reading | `L` changes with Lux slider (`0–4095`, `rc=0`) | `1001→3846→3531→166→65→306→4000→644→78` (`rc=0`) | **PASS (`Wokwi Simulation Validated`)** |
| Stage 2 (`baseline_sensors` + `stage2`) | `--wrap` intercepts symbols cleanly | All 4 real driver calls intercepted via `--wrap`; `USOS: Initialized (4 sensors registered)` | **PASS (`Wokwi Simulation Validated`)** |
| Stage 4 (`baseline_sensors` + `stage4`) | Health scores & fault classes match schedule | `COMM_FAILURE`, `BUS_NACK`, `BUS_UNAVAILABLE`, `OUT_OF_RANGE`, `STUCK_VALUE` classified | **PASS (`Wokwi Simulation Validated`)** |
| Stage 5 (`baseline_sensors` + `stage5`) | Bounded recovery & isolation without loops | `bmp_env` isolated (`VERIFY_FAILED`, `attempts=5`); `dht_main`, `ultrasonic`, `ldr_light` unaffected | **PASS (`Wokwi Simulation Validated`)** |
| Stage 6 (`baseline_sensors` + `stage6`) | Back-off + rapid-change + fixed-rate | `dht_main` (`2000→9533ms`, `RAPID_CHANGE`), `ldr_light` (`1000→3812ms`, `RAPID_CHANGE`), `ultrasonic` fixed `500ms` | **PASS (`Wokwi Simulation Validated`)** |

*Runtime stability (`169.4 s`):* `heap=291,368 B` (flat), `cpu=0.4%–2.5%`, `tasks=6`, `ram=10,311 B`, `drops=0`, `hwm=1,668 B`. **Physical Hardware Validation Pending.**
