# USOS Stage 12 — Step-by-Step Manual Wokwi Verification Guide

**Target Firmware:** `examples/stage12_sensor_verification/<sensor>/`  
**Build Tooling:** ESP-IDF `v5.5.6` + Wokwi for VS Code  
**Evidence Directory:** `docs/testing/stage12/`

---

## Global Build & Launch Workflow (All 14 Sensors)

1. **Build an example** (PowerShell with ESP-IDF `v5.5.6` environment):
   ```powershell
   idf.py -C examples/stage12_sensor_verification/<sensor> build
   ```
2. **Open in VS Code Wokwi:**
   - Open `examples/stage12_sensor_verification/<sensor>/diagram.json` in VS Code (or ensure `wokwi.toml` in that folder is selected).
   - Press `F1` → **Wokwi: Start Simulator** (using `examples/stage12_sensor_verification/<sensor>/wokwi.toml`).
3. **Serial Monitor:** Observe `[USOS]`, `[USOS_PAL]`, `[USOS_OBS]`, `[USOS_SENS]`, `[USOS_FLT]`, and `[USOS_ADAPT]` logs.
4. **Save Evidence:** Copy the full Serial Monitor output to `docs/testing/stage12/<sensor>_log.txt` and mark the sensor's checklist.

> **Illustrative Output Note:** The expected log lines below are *illustrative* patterns showing the format produced by `usos_startup.c` and `usos_observation.c`. Your actual timestamps, CPU %, and heap values will vary slightly.

---

## 1. DHT22 (GPIO 4 — Environmental, 2 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/dht22/{main/main.c,diagram.json,wokwi.toml,CMakeLists.txt,sdkconfig.defaults}`
2. **Wokwi Setup:** `wokwi-dht22` (`dht1`) connected to `esp32-devkit-v1`.
3. **Wiring:**

| Sensor Pin | ESP32 Pin | Purpose |
|---|---|---|
| `VCC` | `3V3` | 3.3 V Power |
| `GND` | `GND.1` | Ground |
| `SDA` | `D4` (GPIO 4) | 1-Wire proprietary data (internal pull-up enabled) |

4. **Simulation Procedure:**
   1. Build and start simulation.
   2. Wait 2 s for initial `USOS_SENS` log (`~24.00C`, `~40.00%`).
   3. Click `dht1` in Wokwi → move Temperature slider to `35.0°C` and Humidity to `75.0%`.
   4. Observe both channels update on the next cycle.
   5. Move Temperature to `-10.0°C` and verify negative sign decoding.
   6. *(Optional)* Delete the `dht1:SDA` wire to verify `COMM_FAILURE` / timeout recovery without crash.
5. **Illustrative Expected Output:**
   `USOS_SENS: dht22_main[DHT22] state=HEALTHY reads=3 err=0 | temperature=35.00C(ok) humidity=75.00%(ok)`
6. **Pass/Fail:** Both `temperature` and `humidity` show `(ok)` and track Wokwi sliders within ±0.5 units; `err=0`.
7. **Evidence:** Save to `docs/testing/stage12/dht22_log.txt`.
8. **Troubleshooting:** Check `dht1:SDA` is on `esp:D4` and `min_rate_ms >= 2000` (DHT22 hardware minimum).
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Temp & Humidity tracked` `[ ] Log saved`

---

## 2. BMP280 (I2C — Unsupported in Native Wokwi)

- **Status:** `UNSUPPORTED IN WOKWI` — Wokwi does not provide a native `wokwi-bmp280` part.
- **Alternative:** Verified at compile time in Stage 11 (`drivers/esp32/environmental/bmp280_driver.c`); requires a custom Wokwi I2C chip or physical `BMP280` hardware in Phase 2.

---

## 3. HC-SR04 (GPIO 5 / 18 — Distance, 1 Channel)

1. **Required Files:** `examples/stage12_sensor_verification/hcsr04/`
2. **Wokwi Setup:** `wokwi-hc-sr04` (`ultrasonic1`), initial `distance = 45 cm`.
3. **Wiring:**

| Sensor Pin | ESP32 Pin | Purpose |
|---|---|---|
| `VCC` | `VIN` (5 V) | 5 V Power |
| `GND` | `GND.2` | Ground |
| `TRIG` | `D5` (GPIO 5) | 10 µs Trigger output |
| `ECHO` | `D18` (GPIO 18) | Echo pulse input |

4. **Simulation Procedure:** Start simulation → verify `~45 cm` → click `ultrasonic1` and move slider to `120 cm`, then `25 cm`, then `420 cm` (out-of-range check > 400 cm).
5. **Illustrative Expected Output:** `USOS_SENS: hcsr04_main[HCSR04] state=HEALTHY reads=4 err=0 | distance=120.00cm(ok)`
6. **Pass/Fail:** Distance tracks slider within ±2 cm for `2..400 cm`; `>400 cm` triggers `OUT_OF_RANGE` (`inv`) without crash.
7. **Evidence:** Save to `docs/testing/stage12/hcsr04_log.txt`.
8. **Troubleshooting:** Ensure `VCC` is on `VIN` and `TRIG`/`ECHO` are not swapped.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Range 2-400 cm tracked` `[ ] OOR tested` `[ ] Log saved`

---

## 4. LDR (GPIO 34 / ADC1_CH6 — Optical, 1 Channel)

1. **Required Files:** `examples/stage12_sensor_verification/ldr/`
2. **Wokwi Setup:** `wokwi-photoresistor-sensor` (`ldr1`).
3. **Wiring:** `ldr1:VCC -> esp:3V3`, `ldr1:GND -> esp:GND.1`, `ldr1:AO -> esp:D34`.
4. **Simulation Procedure:** Start simulation → click `ldr1` → adjust lux slider from dark (`<10 lux`) to bright (`>1000 lux`) → observe `adc_raw` change across `0..4095`.
5. **Illustrative Expected Output:** `USOS_SENS: ldr_main[LDR] state=HEALTHY reads=5 err=0 | adc_raw=2048.00ADC(ok)`
6. **Pass/Fail:** `adc_raw` responds monotonically to lux slider within `0..4095`, `(ok)`.
7. **Evidence:** Save to `docs/testing/stage12/ldr_log.txt`.
8. **Troubleshooting:** Confirm `AO` (analog out), not `DO`, is wired to `esp:D34`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Illumination tracked` `[ ] Log saved`

---

## 5. DS18B20 (GPIO 15 / 1-Wire — Environmental, 1 Channel)

1. **Required Files:** `examples/stage12_sensor_verification/ds18b20/`
2. **Wokwi Setup:** `wokwi-ds18b20` (`temp1`) + `4.7 kΩ` pull-up resistor (`r1`).
3. **Wiring:** `temp1:VCC -> esp:3V3`, `temp1:GND -> esp:GND.1`, `temp1:DQ -> esp:D15`, `r1` between `3V3` and `D15`.
4. **Simulation Procedure:** Start simulation → observe initial `25.50C` → click `temp1` and set slider to `60.0°C`, then `-12.5°C`.
5. **Illustrative Expected Output:** `USOS_SENS: ds18b20_main[DS18B20] state=HEALTHY reads=3 err=0 | temperature=60.00C(ok)`
6. **Pass/Fail:** Temperature matches slider within ±0.2 °C across negative and positive values; `err=0`.
7. **Evidence:** Save to `docs/testing/stage12/ds18b20_log.txt`.
8. **Troubleshooting:** If `err>0` / timeout, verify `4.7k` pull-up `r1` is connected to `D15` and `3V3`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Positive & negative temps tracked` `[ ] Log saved`

---

## 6. BMP180 (I2C0 `0x77` — Environmental, 2 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/bmp180/`
2. **Wokwi Setup:** `board-bmp180` (`bmp1`).
3. **Wiring:** `bmp1:VCC -> esp:3V3`, `bmp1:GND -> esp:GND.1`, `bmp1:SDA -> esp:D21`, `bmp1:SCL -> esp:D22`.
4. **Simulation Procedure:** Start simulation → click `bmp1` → adjust pressure (e.g., `950..1050 hPa`) and temperature (`10..40 °C`) → verify both channels update.
5. **Illustrative Expected Output:** `USOS_SENS: bmp180_main[BMP180] state=HEALTHY reads=4 err=0 | pressure=1013.25hPa(ok) temperature=24.50C(ok)`
6. **Pass/Fail:** Both `pressure` (`300..1100 hPa`) and `temperature` (`-40..85 C`) show `(ok)` and track Wokwi controls.
7. **Evidence:** Save to `docs/testing/stage12/bmp180_log.txt`.
8. **Troubleshooting:** Verify `SDA=D21`, `SCL=D22`, and `dev_addr=0x77`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Pressure & Temp tracked` `[ ] Log saved`

---

## 7. NTC Thermistor (GPIO 35 / ADC1_CH7 — Environmental, 1 Channel)

1. **Required Files:** `examples/stage12_sensor_verification/ntc/`
2. **Wokwi Setup:** `wokwi-ntc-temperature-sensor` (`ntc1`, 10k NTC + 10k series).
3. **Wiring:** `ntc1:VCC -> esp:3V3`, `ntc1:GND -> esp:GND.1`, `ntc1:OUT -> esp:D35`.
4. **Simulation Procedure:** Start simulation → click `ntc1` → sweep temperature slider (`0°C`, `25°C`, `50°C`) → observe calculated `temperature`.
5. **Illustrative Expected Output:** `USOS_SENS: ntc_main[NTC_THERMISTOR] state=HEALTHY reads=4 err=0 | temperature=25.00C(ok)`
6. **Pass/Fail:** Temperature tracks slider within ±2 °C around `25 °C` (`Beta = 3950 K`).
7. **Evidence:** Save to `docs/testing/stage12/ntc_log.txt`.
8. **Troubleshooting:** GPIO 35 is input-only ADC1; ensure `OUT` is connected to `D35`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Temperature tracked` `[ ] Log saved`

---

## 8. MPU6050 (I2C0 `0x68` — Motion/Inertial, 7 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/mpu6050/`
2. **Wokwi Setup:** `wokwi-mpu6050` (`mpu1`).
3. **Wiring:** `mpu1:VCC -> esp:3V3`, `mpu1:GND -> esp:GND.1`, `mpu1:SDA -> esp:D21`, `mpu1:SCL -> esp:D22`.
4. **Simulation Procedure:** Start simulation → click `mpu1` → change Accel X/Y/Z (`g`), Gyro X/Y/Z (`°/s`), and Temp (`°C`) sliders → verify all 7 channels update (`accel` reported in `m/s²`, e.g., `1g ≈ 9.81 m/s²`).
5. **Illustrative Expected Output:** `USOS_SENS: mpu6050_main[MPU6050] state=HEALTHY ... | accel_x=0.00m/s2(ok) ... accel_z=9.81m/s2(ok) gyro_x=...dps(ok) temp=24.00C(ok)`
6. **Pass/Fail:** All 7 channels report `(ok)` and respond to Wokwi sliders (`1g ≈ 9.81 m/s²`).
7. **Evidence:** Save to `docs/testing/stage12/mpu6050_log.txt`.
8. **Troubleshooting:** Ensure `AD0` is left unconnected/GND (`0x68`).
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] All 7 channels tracked` `[ ] Log saved`

---

## 9. PIR HC-SR501 (GPIO 13 — Proximity, 1 Channel)

1. **Required Files:** `examples/stage12_sensor_verification/pir_hcsr501/`
2. **Wokwi Setup:** `wokwi-pir-motion-sensor` (`pir1`).
3. **Wiring:** `pir1:VCC -> esp:3V3`, `pir1:GND -> esp:GND.1`, `pir1:OUT -> esp:D13`.
4. **Simulation Procedure:** Start simulation → wait `> 2 s` for stabilization (`warmup_ms = 2000`) → click `pir1` → click **"Simulate motion"** → observe `motion=1.00bool(ok)` then return to `0.00bool(ok)`.
5. **Illustrative Expected Output:** `USOS_SENS: pir_main[PIR_HCSR501] state=HEALTHY reads=6 err=0 | motion=1.00bool(ok)`
6. **Pass/Fail:** Before 2 s warmup, channel is `inv`; after 2 s, `motion` transitions `0.00 -> 1.00 -> 0.00` `(ok)`.
7. **Evidence:** Save to `docs/testing/stage12/pir_hcsr501_log.txt`.
8. **Troubleshooting:** Wait full 2 seconds after boot before triggering motion.
9. **Checklist:** `[ ] Built` `[ ] Warmup verified` `[ ] Motion 0->1->0 tracked` `[ ] Log saved`

---

## 10. MQ-2 Gas Sensor (GPIO 33 / ADC1_CH5 — Gas, 2 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/mq2/`
2. **Wokwi Setup:** `wokwi-gas-sensor` (`gas1`).
3. **Wiring:** `gas1:VCC -> esp:VIN`, `gas1:GND -> esp:GND.1`, `gas1:AOUT -> esp:D33`.
4. **Simulation Procedure:** Start simulation → click `gas1` → adjust gas level slider → observe `adc_raw` (`0..4095`) and `voltage` (`0..3.3 V`) change. *(Note: Raw ADC/voltage only; calibrated ppm is not claimed without R0 calibration.)*
5. **Illustrative Expected Output:** `USOS_SENS: mq2_main[MQ2] state=HEALTHY reads=5 err=0 | adc_raw=1850.00ADC(ok) voltage=1.49V(ok)`
6. **Pass/Fail:** Both `adc_raw` and `voltage` respond to gas slider and stay within `[0, 4095]` / `[0, 3.35] V`.
7. **Evidence:** Save to `docs/testing/stage12/mq2_log.txt`.
8. **Troubleshooting:** Confirm `AOUT` (not `DOUT`) is connected to `esp:D33`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Raw & Voltage tracked` `[ ] Log saved`

---

## 11. HX711 Load Cell (GPIO 16 DT / GPIO 17 SCK — Load, 1–2 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/hx711/`
2. **Wokwi Setup:** `wokwi-hx711` (`hx1`, `type: 5kg`).
3. **Wiring:** `hx1:VCC -> esp:3V3`, `hx1:GND -> esp:GND.1`, `hx1:DT -> esp:D16`, `hx1:SCK -> esp:D17`.
4. **Simulation Procedure:** Start simulation → click `hx1` → move weight slider (`0 kg` → `2.5 kg` → `5.0 kg`) → verify signed `raw_counts` changes proportionally.
5. **Illustrative Expected Output:** `USOS_SENS: hx711_main[HX711] state=HEALTHY reads=4 err=0 | raw_counts=1050000.00counts(ok)`
6. **Pass/Fail:** `raw_counts` responds to weight slider with `(ok)` and `err=0`.
7. **Evidence:** Save to `docs/testing/stage12/hx711_log.txt`.
8. **Troubleshooting:** Ensure `DT` is `D16` and `SCK` is `D17`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Load counts tracked` `[ ] Log saved`

---

## 12. MFRC522 RFID (SPI2 — Identification, 2 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/mfrc522/`
2. **Wokwi Setup:** `board-mfrc522` (`rfid1`, `uid: DE:AD:BE:EF`).
3. **Wiring:** `3.3V -> 3V3`, `GND -> GND.1`, `SDA -> D5`, `SCK -> D18`, `MISO -> D19`, `MOSI -> D23`, `RST -> D22`.
4. **Simulation Procedure:** Start simulation → verify `card_present=0.00bool(ok)` → click `rfid1` in Wokwi and present/tap the virtual RFID tag → verify `card_present=1.00bool(ok)` and non-zero `uid`.
5. **Illustrative Expected Output:** `USOS_SENS: mfrc522_main[MFRC522] state=HEALTHY reads=6 err=0 | card_present=1.00bool(ok) uid=-559038737.00uid(ok)`
6. **Pass/Fail:** Chip initializes (`VersionReg` valid), `card_present` transitions `0 -> 1` when tag is presented, and `uid` is populated.
7. **Evidence:** Save to `docs/testing/stage12/mfrc522_log.txt`.
8. **Troubleshooting:** Check all 5 SPI/control pins (`D5, D18, D19, D23, D22`) and `3.3V`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Tag tap detected` `[ ] Log saved`

---

## 13. Potentiometer (GPIO 32 / ADC1_CH4 — General I/O, 2 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/potentiometer/`
2. **Wokwi Setup:** `wokwi-potentiometer` (`pot1`).
3. **Wiring:** `pot1:VCC -> esp:3V3`, `pot1:GND -> esp:GND.1`, `pot1:SIG -> esp:D32`.
4. **Simulation Procedure:** Start simulation → rotate `pot1` knob from `0%` → `50%` → `100%` → verify `adc_raw` (`0..4095`) and `percent` (`0..100%`).
5. **Illustrative Expected Output:** `USOS_SENS: pot_main[POTENTIOMETER] state=HEALTHY reads=5 err=0 | adc_raw=2048.00ADC(ok) percent=50.01%(ok)`
6. **Pass/Fail:** Both channels track knob rotation smoothly across `0..100%`.
7. **Evidence:** Save to `docs/testing/stage12/potentiometer_log.txt`.
8. **Troubleshooting:** Verify `SIG` is on `D32`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] 0-100% tracked` `[ ] Log saved`

---

## 14. Analog Joystick (GPIO 32/33 + GPIO 25 — General I/O, 3 Channels)

1. **Required Files:** `examples/stage12_sensor_verification/joystick/`
2. **Wokwi Setup:** `wokwi-analog-joystick` (`joy1`).
3. **Wiring:** `VCC -> 3V3`, `GND -> GND.1`, `VERT -> D32`, `HORZ -> D33`, `SEL -> D25`.
4. **Simulation Procedure:** Start simulation → verify center (`~2048`, `button=0`) → move joystick up/down/left/right and click center button → verify `x_axis`, `y_axis`, and `button` (`0 -> 1`).
5. **Illustrative Expected Output:** `USOS_SENS: joy_main[JOYSTICK] state=HEALTHY reads=6 err=0 | x_axis=4095.00ADC(ok) y_axis=2048.00ADC(ok) button=1.00bool(ok)`
6. **Pass/Fail:** All 3 channels report `(ok)` and respond independently to stick movement and button press.
7. **Evidence:** Save to `docs/testing/stage12/joystick_log.txt`.
8. **Troubleshooting:** Confirm `VERT=D32`, `HORZ=D33`, `SEL=D25`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] X/Y & Button tracked` `[ ] Log saved`

---

## 15. Pushbutton (GPIO 26 — General I/O, 1 Channel)

1. **Required Files:** `examples/stage12_sensor_verification/pushbutton/`
2. **Wokwi Setup:** `wokwi-pushbutton` (`btn1`).
3. **Wiring:** `btn1:1.l -> esp:D26`, `btn1:2.l -> esp:GND.1` (active-low with internal pull-up).
4. **Simulation Procedure:** Start simulation → verify `pressed=0.00bool(ok)` → press and hold `btn1` → verify `pressed=1.00bool(ok)` → release → verify `pressed=0.00bool(ok)`.
5. **Illustrative Expected Output:** `USOS_SENS: btn_main[PUSHBUTTON] state=HEALTHY reads=8 err=0 | pressed=1.00bool(ok)`
6. **Pass/Fail:** State transitions cleanly `0 -> 1 -> 0` with `20 ms` debounce and `err=0`.
7. **Evidence:** Save to `docs/testing/stage12/pushbutton_log.txt`.
8. **Troubleshooting:** Ensure `btn1` is wired between `D26` and `GND.1`.
9. **Checklist:** `[ ] Built` `[ ] Initialized` `[ ] Press/release tracked` `[ ] Log saved`
