# USOS API, Adapter, and Telemetry Specification

**Document Version:** 1.0.0  
**Status:** Frozen — Stage 1 Baseline  
**References:** [SRS.md](file:///d:/Projects/College/USOS/SRS.md) (`IF-001`–`IF-005`, `INT-001`–`INT-005`) | [Architecture.md](file:///d:/Projects/College/USOS/Architecture.md)

---

## 1. Developer-Facing Integration API (`usos.h`)

USOS exposes a **single-header, declarative integration boundary** (`#include "usos.h"` / `#include <usos.h>`). Application developers do **not** call `USOS_Init()`, `USOS_ReadSensor()`, or `USOS_Update()` inside their application loop. Initialization is handled via static `const` adapter registration combined with `-Wl,--wrap=app_main` (see [ADR-001](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md)).

> **Transitional Note:** During Stages 2–7, reference examples include manual `__wrap_*`, `__real_*`, and trampoline definitions as internal scaffolding. Eliminating that boilerplate via build-system automation so applications contain strictly `#include "usos.h"` and `USOS_ADAPTER(...)` is scheduled for **Phase 4-1, Stage 8**.

### 1.1 `USOS_ADAPTER(...)` Declarative Configuration (Target C/C++ Structure)

```c
// Conceptual target structure (finalized in Phase 4-1 Stage 2)
typedef struct {
    const char *id;
    usos_sensor_type_t type;       // DHT22, BMP280, HCSR04, LDR, MPU6050
    usos_bus_type_t bus;           // GPIO, I2C, SPI, ADC
    uint8_t bus_port;              // e.g., I2C_NUM_0
    uint16_t address_or_pin;       // I2C addr or GPIO/ADC pin
    float valid_min;
    float valid_max;
    uint32_t min_rate_ms;          // Minimum sampling interval (fastest sampling)
    uint32_t max_rate_ms;          // Maximum sampling interval (slowest sampling)
    uint32_t required_rate_ms;     // Fixed required interval when adaptive_allowed == false
    bool adaptive_allowed;
    bool cache_enabled;            // Opt-in adaptive caching (default: false / pass-through)
    bool allow_stale_on_init_fail; // Permit cached return after failed initial read (default: false)
    bool task_restart_safe;        // Opt-in for task-level recovery (default: false)
    int (*reinit_fn)(void);        // Optional driver reinit callback
    int (*hw_reset_fn)(void);      // Optional hardware/power reset callback
    const char *wrapped_symbol;    // Tier 1: Target C symbol for --wrap (e.g., "DHT_Read")
} usos_sensor_config_t;
```

### 1.2 Sampling Interval Semantics
- `min_rate_ms`: Minimum interval in milliseconds (**fastest** allowed sampling rate).
- `max_rate_ms`: Maximum interval in milliseconds (**slowest** allowed sampling rate).
- `required_rate_ms`: Fixed required interval in milliseconds when `adaptive_allowed == false`.
- Invariant: `min_rate_ms <= current_interval_ms <= max_rate_ms`.

---

## 2. Internal Core Interfaces (Platform-Independent)

### 2.1 Observation Event (`usos_obs_event_t` — 20 Bytes Packed)
Fixed-size struct pushed non-blockingly (`O(1)`) from wrappers/monitors into `usos_obs_queue`:
- `uint32_t timestamp_ms`
- `int32_t status_code` (`0` = OK, negative = error/timeout)
- `uint32_t latency_us`
- `float value` (for sensor readings)
- `uint8_t component_id`
- `uint8_t domain` (`usos_obs_domain_t`: `SENSOR`, `HARDWARE`, `RUNTIME`, `RESOURCE`)
- `uint8_t flags` (Bit 0: `USOS_OBS_FLAG_FROM_CACHE`)
- `uint8_t reserved`

### 2.2 Platform Abstraction Layer (`platform/`)
- `usos_pal_rtos.h`: `usos_pal_tick_ms()`, `usos_pal_heap_free()`, `usos_pal_heap_min()`, `usos_pal_task_snapshot()`, `usos_pal_queue_send_isr_safe()`.
- `usos_pal_hw.h`: `usos_pal_bus_recover(bus, port)`, `usos_pal_gpio_reset(pin, pulse_ms)`, `usos_pal_wdt_status()`.

### 2.3 Reliability Engine Interfaces (Stage 4)
- `include/usos_reliability_types.h`: Defines `usos_health_factors_t`, `usos_health_config_t`, `usos_component_health_t`, `usos_system_health_t`, `usos_fault_type_t`, `usos_fault_severity_t`, `usos_fault_event_t`, and `usos_fault_thresholds_t`.
- `include/usos_health_engine.h`: Deterministic weighted `0–100` scoring, hysteresis state machine, and Stage 5 hooks (`usos_health_engine_enter_recovery()`, `usos_health_engine_notify_recovery_result()`).
- `include/usos_fault_detector.h`: Deduplicated active-fault bitmask evaluation across sensor, bus, runtime, heap, stack, and watchdog domains.
- `include/usos_fault_history.h`: Static `CONFIG_USOS_FAULT_HISTORY_SIZE`-entry ring buffer with chronological retrieval (`usos_fault_history_get()`).

### 2.4 Recovery Engine Interfaces (Stage 5)
- `include/usos_recovery_types.h`: Defines `usos_recovery_tier_t` (`NONE`, `RETRY`, `REINIT_DRIVER`, `RESET_HW`, `TASK_RESTART`, `ISOLATED`), `usos_recovery_state_t` (`IDLE`, `EXECUTING`, `VERIFYING`, `COOLDOWN`, `ISOLATED`), `usos_recovery_policy_t`, `usos_recovery_budget_t`, `usos_recovery_verify_t`, and `usos_recovery_ctx_t`.
- `include/usos_recovery.h`: Exposes `usos_recovery_init()`, `usos_recovery_set_policy()`, `usos_recovery_bind_retry_fn()`, `usos_recovery_on_fault()`, `usos_recovery_tick()`, `usos_recovery_is_isolated()`, `usos_recovery_get_ctx()`, `usos_recovery_static_ram()`, and policy/verification helpers.
- `include/usos_pal_hw.h`: Adds `usos_pal_task_restart_safe(uint8_t sensor_index)` for opt-in task-level recovery.

### 2.5 Adaptive Sampling Engine Interfaces (Stage 6)
- `include/usos_adaptive_types.h`: Defines `usos_adaptive_mode_t` (`NORMAL`, `STABLE`, `HIGH_ACTIVITY`, `DIAGNOSTIC`, `RESOURCE_CONSTRAINED`, `FIXED`), `usos_adaptive_roc_class_t`, `usos_adaptive_resource_class_t`, `usos_adaptive_reason_t`, `usos_adaptive_policy_config_t`, `usos_adaptive_sensor_state_t`, and `usos_adaptive_trace_event_t`.
- `include/usos_adaptive.h`: Exposes `usos_adaptive_init()`, `usos_adaptive_set_policy()`, `usos_adaptive_default_policy()`, `usos_adaptive_on_sensor_event()`, `usos_adaptive_tick()`, `usos_adaptive_get_sensor()`, `usos_adaptive_get_interval_ms()`, `usos_adaptive_trace_count()`, `usos_adaptive_trace_total()`, `usos_adaptive_trace_get()`, and `usos_adaptive_static_ram()`.
- `include/usos_registry.h`: Provides `usos_registry_invalidate_cache(uint8_t index)` to mark a cached sensor entry invalid so the next wrapper call queries the underlying driver, plus `cache_hits` and `cache_misses` counters in `usos_sensor_entry_t`.

---

## 3. MQTT Telemetry Contract (`IF-004`)

### 3.1 Topic Hierarchy
- `usos/<device_id>/register` — Device & sensor metadata (retained, on boot)
- `usos/<device_id>/health` — Periodic system + per-component health scores & factor breakdowns
- `usos/<device_id>/sensors` — Batched sensor readings & current adaptive sampling intervals (`interval_ms`)
- `usos/<device_id>/runtime` — FreeRTOS CPU %, free heap, stack high-water marks, USOS self-overhead
- `usos/<device_id>/events` — Fault detection, recovery transitions, and adaptation reason events

### 3.2 Example Health & Event Payloads (Batched JSON)

```json
{
  "device_id": "esp32-lab-01",
  "ts_ms": 124500,
  "system_health": 82,
  "state": "DEGRADED",
  "factors": {
    "sensor_comm": 95,
    "runtime_health": 88,
    "memory_health": 91
  },
  "components": [
    {"id": "dht_main", "score": 62, "state": "DEGRADED", "interval_ms": 1000, "faults": 2}
  ]
}
```

```json
{
  "device_id": "esp32-lab-01",
  "ts_ms": 124520,
  "event": "RECOVERY",
  "component": "dht_main",
  "fault_type": "COMM_TIMEOUT",
  "action": "REINIT_DRIVER",
  "attempt": 1,
  "result": "SUCCESS"
}
```
