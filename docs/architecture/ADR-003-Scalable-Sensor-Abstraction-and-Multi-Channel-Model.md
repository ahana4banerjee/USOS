# ADR-003: Scalable Sensor Abstraction and Multi-Channel Data Model

**Status:** Proposed / Approved for Stage 9 Implementation  
**Date:** 2026-12-25  
**Related Requirements:** `INT-001`–`INT-005`, `HLT-001`–`HLT-004`, `FLT-001`–`FLT-005`, `ADP-001`–`ADP-006`, `SCL-001`–`SCL-005`

---

## 1. Context & Problem Statement

The Phase 1 Stages 2–8 implementation proved zero-boilerplate `--wrap` integration and deterministic reliability across 4 baseline sensors (`DHT22`, `BMP280`, `HC-SR04`, `LDR`). However, auditing the codebase revealed four scalability bottlenecks when expanding to 15+ sensors across 8 functional categories and 4–16 concurrent sensor instances:

1. **Single-Scalar Data Model:** `usos_obs_event_t` (`float value`), `usos_wrap_dispatch(..., float *out_val)`, and `usos_sensor_stats_t` carry only a single `float`. Multi-channel sensors (`DHT22` temp + humidity, `MPU6050` 6-axis + temp, `Analog Joystick` X/Y/button) either require side-channel getters (`DHT_GetLastHumidity()`) or cannot have all channels observed and range-validated by USOS.
2. **Flat Model Enumeration:** `usos_sensor_type_t` mixes specific chip models without separating functional category (`ENVIRONMENTAL`, `MOTION_INERTIAL`, etc.) from communication bus (`I2C`, `SPI`, `ADC`, `GPIO`, `1WIRE`), and `usos_bus_type_t` lacks `USOS_BUS_1WIRE`.
3. **Single-Symbol `--wrap` Collision:** `usos_wrap_dispatch()` resolves `usos_registry_find_by_symbol()` first. Multiple instances sharing a driver function (e.g., two `DS18B20` sensors or multiple analog channels sharing one ADC helper) cannot be distinguished by symbol name alone.
4. **Registry & Bus Capacity Limits:** `USOS_MAX_SENSORS` defaults to `8`, and `usos_hw_monitor` tracks bus stats by `usos_bus_type_t` (`5` slots) rather than `(bus_type, bus_port)`.

---

## 2. Considered Alternatives

1. **Keep single-scalar `float` and register each channel as a separate sensor:** Rejected because a 7-channel `MPU6050` would consume 7 registry slots, duplicate I2C bus/recovery state 7 times, and break physical sensor identity.
2. **Heap-allocated variable-length channel arrays per sample:** Rejected per `ADR-002` (no `malloc`/`free` in the reliability hot path).
3. **Static bounded multi-channel sample (`USOS_MAX_CHANNELS = 8`) + dual Tier-1/Tier-2 dispatch + source-level backward compatibility:** **SELECTED.**

---

## 3. Selected Architecture

### 3.1 Two-Axis Classification & Capabilities
- **Functional Categories (`usos_sensor_category_t`):** `ENVIRONMENTAL`, `MOTION_INERTIAL`, `DISTANCE_PROXIMITY`, `LIGHT_OPTICAL`, `GAS_AIR_QUALITY`, `LOAD_FORCE`, `ID_COMM`, `ANALOG_DIGITAL_IO`, `CUSTOM`.
- **Capability Bitmask (`usos_sensor_caps_t`):** `TEMPERATURE`, `HUMIDITY`, `PRESSURE`, `ACCEL`, `GYRO`, `DISTANCE`, `ANALOG`, `DIGITAL`, `GAS`, `LOAD`, `RFID`.
- **Bus Types (`usos_bus_type_t`):** Add `USOS_BUS_1WIRE`; expand `usos_hw_monitor` to track `(bus_type, bus_port)` up to `USOS_MAX_BUS_INSTANCES`.

### 3.2 Generic Multi-Channel Data Representation
- Define `usos_value_type_t` (`FLOAT`, `INT32`, `BOOL`), `usos_channel_value_t` (`type`, union `{ float f; int32_t i; bool b; }`, `valid`, `unit`), and `usos_sensor_sample_t`:
  - `uint32_t timestamp_ms` (sample-level monotonic timestamp)
  - `int32_t status_code` (driver return code)
  - `uint8_t channel_count` (`1..USOS_MAX_CHANNELS`, with `USOS_MAX_CHANNELS = 8`)
  - `usos_channel_value_t channels[USOS_MAX_CHANNELS]`
- **Observation Granularity:** Existing single-value `--wrap` calls emit one `usos_obs_event_t` for channel `0`. Multi-channel Tier-2 adapter reads emit one `usos_obs_event_t` per active channel (tagging `channel_idx`) so `usos_obs_queue` remains small and fixed-size (`20 B` per event, zero `malloc`).
- **Channel-Level Health & Validation:** `usos_sensor_config_t` supports an optional channel descriptor table (`name`, `unit`, `valid_min`, `valid_max`). Health, fault (`OUT_OF_RANGE`, `NAN_VALUE`, `STUCK_VALUE`), recovery, and adaptive engines remain 100% sensor-model-independent.

### 3.3 Multiple Instances & Dual Integration
- **Unique Instance IDs:** Every registered sensor instance has a unique string `id` in `s_registry[USOS_MAX_SENSORS]` (`USOS_MAX_SENSORS` default `16`, configurable `1..32`) with independent stats, health, recovery, and adaptive state.
- **Tier 1 (`--wrap`):** Preserved for single-symbol C drivers (`int fn(float *)`). Explicitly documented as limited to non-inlined C symbols with unique 1:1 sensor mapping.
- **Tier 2 (Explicit Instance Adapter):** `usos_adapter_read(const char *sensor_id, usos_sensor_sample_t *out_sample)` invokes the sensor's bound `read_fn(ctx, &sample)` using `sensor_id` and `driver_ctx` (pin, I2C address, 1-Wire ROM ID), cleanly supporting multiple instances of the same driver.

### 3.4 Compatibility Strategy
- **Source-Level Compatibility (Guaranteed):** Existing `USOS_ADAPTER(...)` initializers and `DHT_Read(&t)` call sites compile unchanged (`0`/NULL defaults map to `channel_count = 1` using `valid_min`/`valid_max`).
- **Binary ABI Compatibility (Not Claimed):** Because `usos_obs_event_t`, `usos_sensor_config_t`, and `usos_sensor_stats_t` evolve to support `channel_idx` and multi-channel stats, USOS guarantees **source-level** and **telemetry JSON** compatibility (`"val"` retained for channel `0` alongside optional `"channels"` array), not cross-version binary ABI compatibility.

### 3.5 USOS Driver Ownership & Zero-Code Binding (Critical Principle)
All sensor hardware drivers, sensor adapters, and driver interfaces **belong to the USOS library/component itself**—never inside `examples/*` or user application directories:
```text
drivers/
├── interfaces/          # Platform-independent sensor driver contracts
├── adapters/            # USOS_SENSOR_* bindings (auto-bind init/read/reinit/reset)
└── esp32/
    ├── environmental/   # dht22, bmp280, bmp180, ds18b20, ntc
    ├── motion/          # mpu6050, pir_hcsr501
    ├── distance/        # hcsr04
    ├── optical/         # ldr
    ├── gas/             # mq2
    ├── load/            # hx711
    ├── identification/  # mfrc522
    └── general_io/      # potentiometer, joystick, pushbutton
```
- **Zero-Code Application Contract:** Application `main.c` requires **only** `#include "usos.h"` and `USOS_ADAPTER(...)`. USOS internally selects, initializes, and samples bundled drivers via `USOS_SENSOR_*` macro bindings (`init_fn`, `read_fn`, `reinit_fn`, `hw_reset_fn`), so USOS monitoring works even when `app_main()` contains zero sensor-driver includes or manual polling calls. Tier-1 `--wrap` remains available when an application also calls C driver APIs directly.

---

## 4. Consequences & Trade-Offs
- **Positive:** Zero sensor-model conditionals in core engines; supports 16+ concurrent sensors, multi-channel IMUs/environmental sensors, and shared buses without dynamic allocation.
- **Trade-off:** Static RAM increases slightly with `USOS_MAX_SENSORS = 16` and per-channel bounds/stats, bounded at compile time via `Kconfig`.
