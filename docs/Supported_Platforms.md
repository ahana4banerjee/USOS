# USOS Supported Platforms (`v1.0.0`)

## 1. Platform & RTOS Support Boundary

| Platform / Framework | Status in `v1.0.0` | Notes |
|---|---|---|
| **ESP32 + ESP-IDF (`>= 5.5.0`, tested `v5.5.6`) + FreeRTOS** | **Supported** | Full PAL (`GPIO`, `ADC1`, `I2C`, `SPI`, `UART`, `1-Wire`, `WDT`, `FreeRTOS`, `Wi-Fi/MQTT`) |
| **Host (`x86_64` / MinGW / GCC C11) Mock PAL** | **Supported (Unit Tests Only)** | Used for `tests/unit/` (`11/11` CTest suites) |
| **Arduino / STM32 / Raspberry Pi Pico / Other RTOS** | **Not Supported** | Planned for Phase 4-2 |

## 2. Bundled Sensor Drivers (`15/15` in `drivers/esp32/`)

| Sensor | Interface | Wokwi Status | Physical Hardware Status |
|---|---|---|---|
| **DHT22** | GPIO (1-Wire) | **Wokwi Verified** | Physical Hardware Validation Pending |
| **BMP180** | I2C | **Wokwi Verified** | Physical Hardware Validation Pending |
| **NTC Thermistor** | ADC1 | **Wokwi Verified** | Physical Hardware Validation Pending |
| **HC-SR04** | GPIO (Pulse/Echo) | **Wokwi Verified** | Physical Hardware Validation Pending |
| **PIR HC-SR501** | GPIO (Digital) | **Wokwi Verified** | Physical Hardware Validation Pending |
| **LDR** | ADC1 | **Wokwi Verified** | Physical Hardware Validation Pending |
| **MPU6050** | I2C | **Wokwi Verified** | Physical Hardware Validation Pending |
| **MQ-2** | ADC1 | **Wokwi Verified** | Physical Hardware Validation Pending |
| **MFRC522** | SPI2 | **Wokwi Verified** | Physical Hardware Validation Pending |
| **Potentiometer** | ADC1 | **Wokwi Verified** | Physical Hardware Validation Pending |
| **Analog Joystick** | ADC1 + GPIO | **Wokwi Verified** | Physical Hardware Validation Pending |
| **Pushbutton** | GPIO (Digital) | **Wokwi Verified** | Physical Hardware Validation Pending |
| **BMP280** | I2C | *Unsupported in Wokwi (no native part)* | Physical Hardware Validation Pending |
| **DS18B20** | 1-Wire | *Deferred in Stage 12* | Physical Hardware Validation Pending |
| **HX711** | GPIO (2-Wire) | *Deferred in Stage 12* | Physical Hardware Validation Pending |
