# System and Software Architecture Specification
## Universal Sensor Operating System (USOS)

**Document Version:** 1.1.0  
**Status:** Frozen — Phase 1 Complete (Stages 1–14, incl. `ADR-003` & `ADR-004`)  
**Primary Source of Truth:** [USOS Complete Project Design.md](file:///d:/Projects/College/USOS/USOS%20Complete%20Project%20Design.md) | [SRS.md](file:///d:/Projects/College/USOS/SRS.md)

---

## 1. Architectural Overview

USOS is a **layered, event-driven embedded reliability middleware** positioned between an existing FreeRTOS application and the underlying RTOS/HAL/Hardware stack. Its architecture separates **platform-independent reliability intelligence** (observation aggregation, health scoring, fault detection, adaptive policy, bounded recovery) from **platform-specific bindings** (ESP32 HAL, FreeRTOS runtime hooks, linker/wrapper integration, MQTT transport) and **external monitoring infrastructure** (MQTT broker, FastAPI, PostgreSQL, React dashboard).

---

## 2. Design Principles

1. **Declarative Integration Boundary:** The application developer describes the system once via `USOS_ADAPTER(...)`; USOS manages reliability internally.
2. **Core-Platform Separation:** Core reliability engines compile as pure C/C++ with zero direct calls to ESP-IDF or FreeRTOS APIs, enabling host-based unit testing.
3. **Static & Bounded Resource Usage:** Fixed-size arrays, ring buffers, and statically allocated FreeRTOS tasks/queues prevent heap fragmentation.
4. **Event-Driven over Polling:** Sensor read hooks and fault interrupts push lightweight events into USOS rather than polling all drivers continuously.
5. **Bounded Self-Healing:** Every recovery path has finite retries, cooldowns, and escalation limits.
6. **Autonomous Local Operation:** Network/dashboard unavailability never degrades local fault detection or recovery.

---

## 3. Overall System Architecture

```mermaid
flowchart TB
    subgraph APP["Application Layer (Unmodified Logic)"]
        A1["User Tasks (e.g., DHT_Read, BMP280_ReadPressure, Control Logic)"]
    end

    subgraph USOS["USOS Middleware"]
        INT["1. Integration / Adapter Layer<br/>(USOS_ADAPTER, Wrappers, Linker Hooks)"]
        OBS["2. Observation Engine<br/>(Sensor, Hardware, Runtime, Resource Monitors)"]
        REL["3. Reliability Engine<br/>(Health Assessment + Fault Detection)"]
        ADP["4. Adaptive Sampling Engine<br/>(Sampling & Monitoring Rate Policy)"]
        REC["5. Recovery / Self-Healing Engine<br/>(Retry, Reinit, Reset, Isolate)"]
        TEL["6. Telemetry Engine<br/>(Event Batching, Serialization, MQTT Client)"]
        PAL["7. Platform Abstraction Layer (PAL)<br/>(RTOS & HAL Interfaces)"]
    end

    subgraph PLATFORM["Platform & Hardware"]
        RTOS["FreeRTOS (Tasks, Queues, Timers, TWDT, Stats)"]
        HAL["ESP-IDF HAL (I2C, SPI, UART, GPIO, ADC)"]
        HW["Hardware (ESP32, DHT22, BMP280, HC-SR04, LDR, MPU6050)"]
    end

    subgraph EXT["External Monitoring Infrastructure"]
        MQTT["MQTT Broker"]
        API["FastAPI Backend"]
        DB["PostgreSQL"]
        UI["React + Vite Dashboard"]
    end

    A1 -->|"Sensor / Driver Calls"| INT
    INT -->|"Observation Events"| OBS
    OBS --> REL
    REL --> ADP
    REL --> REC
    ADP -->|"Rate / Cache Policy"| INT
    REC -->|"Reset / Reinit"| PAL
    REL --> TEL
    ADP --> TEL
    REC --> TEL
    OBS --> PAL
    PAL --> RTOS
    RTOS --> HAL
    HAL --> HW
    TEL -.->|"MQTT (Async, Optional)"| MQTT
    MQTT --> API
    API --> DB
    DB --> API
    API --> UI
```

---

## 4. Layered Architecture

| Layer | Responsibility | Portability |
| :--- | :--- | :--- |
| **Application Layer** | Existing user tasks and business/control logic. | User-owned |
| **USOS Integration Layer** | `usos.h`, `USOS_ADAPTER(...)`, driver wrappers, compile/link hooks. | Platform/build-coupled |
| **USOS Core Middleware** | Registry, Observation aggregation, Health, Fault, Adaptive, Recovery, Telemetry formatting. | **Platform-independent (C/C++)** |
| **Platform Abstraction Layer (PAL)** | Abstracts RTOS timing/tasks/memory and HAL bus/GPIO/reset primitives. | Interface is portable; impl is platform-specific |
| **FreeRTOS + HAL + Hardware** | Execution scheduler, peripheral drivers, physical MCU and sensors. | ESP32 / FreeRTOS |
| **External Infrastructure** | MQTT broker, FastAPI ingestion/API, PostgreSQL, React UI. | Host / Server |

---

## 5. Module Architecture (12 Core Modules)

To maintain strict modularity and traceability with the project design, USOS is structured into 12 well-bounded modules:

```mermaid
flowchart LR
    INT["1. Integration / Adapter"] --> SML["2. Sensor Management (Registry)"]
    INT --> OBS["3. Observation Engine"]
    HWM["4. Hardware Monitoring"] --> OBS
    RTM["5. Runtime Monitoring"] --> OBS
    RSM["6. Resource Monitoring"] --> OBS
    OBS --> SML
    OBS --> HLT["7. Health Assessment Engine"]
    OBS --> FLT["8. Fault Detection Engine"]
    HLT --> FLT
    FLT --> REC["9. Recovery / Self-Healing Engine"]
    HLT --> ADP["10. Adaptive Sampling Engine"]
    FLT --> ADP
    RSM --> ADP
    REC --> SML
    ADP --> SML
    HLT --> TEL["11. Telemetry Engine"]
    FLT --> TEL
    REC --> TEL
    ADP --> TEL
    HWM --> PAL["12. Platform Abstraction Layer"]
    RTM --> PAL
    REC --> PAL
```

| # | Module | Primary Responsibility | Does NOT Do |
| :--- | :--- | :--- | :--- |
| 1 | **Integration / Adapter Layer** | Parses `USOS_ADAPTER` config, registers sensors/hooks, intercepts driver calls. | Execute recovery or compute health scores. |
| 2 | **Sensor Management Layer** | Maintains static sensor/component registry (state, rates, counts, timestamps). | Directly access hardware pins/buses. |
| 3 | **Observation Engine** | Collects, normalizes, and timestamps events from sensors, HW, runtime, and resources. | Classify faults or trigger resets. |
| 4 | **Hardware Monitoring** | Tracks I2C/SPI/UART errors, bus timeouts, GPIO/ADC status, and peripheral availability. | Manage FreeRTOS tasks. |
| 5 | **Runtime Monitoring** | Tracks FreeRTOS task states, CPU %, stack high-water marks, heap, TWDT events. | Interpret application logic. |
| 6 | **Resource Monitoring** | Tracks USOS's own RAM, CPU, queue depth, and active monitor count. | Modify application task priorities. |
| 7 | **Health Assessment Engine** | Computes `0–100` factor-weighted health scores and `HEALTHY/DEGRADED/FAULT/RECOVERY` states. | Execute hardware resets. |
| 8 | **Fault Detection Engine** | Applies deterministic/statistical rules to classify faults and log fault history. | Perform recovery actions directly. |
| 9 | **Recovery / Self-Healing Engine** | Executes bounded tiered recovery state machine and post-recovery verification. | Bypass retry/cooldown limits. |
| 10 | **Adaptive Sampling Engine** | Adjusts sampling/monitoring intervals within `min_rate`/`max_rate` constraints. | Override `adaptive_allowed == false`. |
| 11 | **Telemetry Engine** | Batches, serializes, and asynchronously publishes telemetry via MQTT. | Block local USOS loop on network failure. |
| 12 | **Platform Abstraction Layer (PAL)** | Provides uniform C interfaces for RTOS ticks, tasks, heap/stack, and HAL resets/buses. | Contain business or reliability policy. |

---

## 6. Integration / Adapter Architecture

### 6.1 Realistic Tiered Interception & Initialization Strategy
Universal binary interception of arbitrary C/C++ functions is not technically feasible on embedded toolchains. USOS therefore uses a **three-tier, build-integrated interception strategy** behind the single `USOS_ADAPTER(...)` boundary:

1. **Tier 1 — GNU Linker `--wrap` (`-Wl,--wrap=<func>` in ESP-IDF/CMake) [Primary for C drivers]:**
   - The application calls `DHT_Read(&temp)` unchanged.
   - The linker redirects `DHT_Read` to `__wrap_DHT_Read`, which records entry timestamp, invokes `__real_DHT_Read`, records latency/return code/value, notifies the Observation Engine, and enforces adaptive caching/interval policies if configured.
2. **Tier 2 — Explicit Adapter-Bound Wrappers / Shims [For C++ objects or inline/header-only drivers]:**
   - Where `--wrap` cannot intercept (e.g., C++ methods, `static inline` functions, or closed-source binaries), `USOS_ADAPTER` binds an explicit wrapper or shim at compile time.
3. **Tier 3 — Hardware / HAL-Level Hooks [For bus-level events]:**
   - I2C/SPI/UART/ADC/TWDT error counters hook into ESP-IDF HAL return codes or bus wrappers.

**Startup Initialization (`-Wl,--wrap=app_main`):** Rather than relying on GCC `__attribute__((constructor))` (which executes before the FreeRTOS scheduler is active and risks static initialization order issues), `USOS_ADAPTER(...)` expands to a pure compile-time `static const` configuration struct and USOS wraps `app_main` via `-Wl,--wrap=app_main`. `__wrap_app_main()` initializes USOS static queues and `usos_task` after the FreeRTOS scheduler is running, then invokes `__real_app_main()` (see [ADR-001](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md)).

> **Stage 8 Zero-Boilerplate Integration & CMake Wrapper Lifecycle:** As of Phase 4-1, Stage 8, application code requires **only** `#include "usos.h"` and `USOS_ADAPTER(...)`. Calling `usos_register_adapter(TARGET ${COMPONENT_LIB})` in `main/CMakeLists.txt` either accepts explicit `WRAP_SYMBOLS` or auto-discovers `.wrapped_symbol = "..."` entries from `main.c`, validates C identifiers, deduplicates symbols, generates `${CMAKE_CURRENT_BINARY_DIR}/usos_gen/usos_generated_wrappers.c` in the build directory (written only on content change to preserve incremental builds), compiles it into the component, and propagates `-Wl,--wrap=<symbol>` to the final ELF executable. Tier 2 explicit shims remain supported for C++ methods, `static inline` functions, or closed-source binaries.

```mermaid
sequenceDiagram
    participant App as Application Task
    participant Wrap as Integration Wrapper (__wrap_*)
    participant Obs as Observation Engine
    participant Adp as Adaptive Policy / Cache
    participant Real as Real Driver (__real_*)

    App->>Wrap: DHT_Read(&temp)
    Wrap->>Adp: Check policy (Pass-through default vs. Opt-in cache)
    alt cache_enabled == true AND cache valid AND initial read succeeded
        Adp-->>Wrap: Return cached reading (original timestamp, marked cached/stale)
    else Pass-through (default) OR sample interval elapsed
        Wrap->>Obs: Record call start (timestamp)
        Wrap->>Real: __real_DHT_Read(&temp)
        Real-->>Wrap: status + value
        Wrap->>Obs: Push SensorObservationEvent(latency, status, value)
    end
    Wrap-->>App: Return status + value
```

---

## 7. Sensor Plugin Architecture (Evolved for Stage 9 — Planned)

Each registered sensor instance is described in the static registry (`s_registry[USOS_MAX_SENSORS]`, default `16`, configurable `1..32`) via an extended **Sensor Descriptor** (`usos_sensor_config_t`) separating functional category from communication interface (see [ADR-003](docs/architecture/ADR-003-Scalable-Sensor-Abstraction-and-Multi-Channel-Model.md)):
- **Static Instance Identity:** Unique string `id`, model `type`, functional `category` (`ENVIRONMENTAL`, `MOTION_INERTIAL`, `DISTANCE_PROXIMITY`, `LIGHT_OPTICAL`, `GAS_AIR_QUALITY`, `LOAD_FORCE`, `ID_COMM`, `ANALOG_DIGITAL_IO`), and `capabilities` bitmask (`TEMPERATURE`, `HUMIDITY`, `PRESSURE`, `ACCEL`, `GYRO`, `DISTANCE`, `ANALOG`, `DIGITAL`, `GAS`, `LOAD`, `RFID`).
- **Bus & Addressing:** `bus` (`GPIO`, `I2C`, `SPI`, `UART`, `ADC`, `1WIRE`), `bus_port`, and `address_or_pin` (plus driver context for multi-instance disambiguation).
- **Generic Multi-Channel Sample (`usos_sensor_sample_t`):** Supports `1..USOS_MAX_CHANNELS` (`8`) typed channels (`FLOAT`, `INT32`, `BOOL`) with per-channel units, validity flags, and `(valid_min, valid_max)` bounds. Tier-1 `--wrap` continues as a zero-boilerplate fast path for unique single-symbol C drivers, while Tier-2 `usos_adapter_read(sensor_id, &sample)` supports multi-channel and multi-instance drivers cleanly.
- **Reusable Driver & Ownership Layout (Stage 9–11 Planned):** All sensor drivers, adapters, and platform drivers belong strictly to the USOS component (`drivers/interfaces/`, `drivers/adapters/`, `drivers/esp32/{environmental,motion,distance,optical,gas,load,identification,general_io}/`, `platform/{common,esp32,mock}/`)—never inside `examples/*`. Bundled `USOS_SENSOR_*` macros auto-bind internal `init_fn`, `read_fn`, `reinit_fn`, and `hw_reset_fn` callbacks so USOS initializes and samples configured sensors even when `app_main()` has zero sensor-driver includes or manual polling calls.
- **USOS vs. Application Responsibilities:**
  - *Application owns:* `#include "usos.h"`, declarative `USOS_ADAPTER(...)` (sensor models, pins/addresses, sampling bounds), and its own business/display/actuator logic.
  - *USOS owns:* Sensor drivers, adapters, platform HAL/RTOS/telemetry drivers, auto-registration, auto-initialization, observation, health, fault detection, recovery, adaptive sampling, and MQTT telemetry.

New sensors can be added as declarative descriptors without modifying the Health, Fault, Adaptive, Recovery, or Telemetry engines.

---

## 8. Hardware Abstraction (PAL) & Platform Identity (Stage 10 — Planned)

To eliminate direct FreeRTOS/ESP-IDF includes from `src/telemetry/` and enable future board portability, the Platform Abstraction Layer (`platform/common/`, `platform/esp32/`, `platform/mock/`) is partitioned into four focused interfaces (see [ADR-004](docs/architecture/ADR-004-Platform-Identity-and-PAL-Architecture.md)):
- **`usos_pal_platform.h`**: Compile-time board identity (`CONFIG_USOS_BOARD_*`), runtime MCU/revision discovery (`usos_platform_info_t`), and hardware capability bitmask (`GPIO`, `ADC`, `I2C`, `SPI`, `UART`, `1WIRE`, `TIMER`, `WIFI`, `RUNTIME_STATS`, `HEAP_INFO`).
- **`usos_pal_rtos.h`**: Static tasks (`usos_task`, `usos_tel_task`), static queues, static mutexes (`usos_pal_mutex_*`), monotonic `tick_ms`/`tick_us`, heap free/min, and FreeRTOS runtime stats.
- **`usos_pal_hw.h`**: Peripheral/bus operations, real I2C `usos_pal_bus_recover()`, `usos_pal_gpio_reset()`, `usos_pal_wdt_status()`, and `usos_pal_task_restart_safe()`.
- **`usos_pal_telemetry.h`**: Asynchronous Wi-Fi/MQTT transport boundary so `src/telemetry/` contains zero `freertos/*` or `esp_*` headers.

```mermaid
flowchart TB
    CORE["USOS Core Engines + Telemetry Core (src/)<br/>(Zero FreeRTOS / ESP-IDF headers)"] --> PAL["PAL Interfaces (include/usos_pal_*.h)"]
    PAL --> COM["platform/common/<br/>(Capability & Pin Validators)"]
    PAL --> ESP["platform/esp32/<br/>(ESP-IDF HAL, FreeRTOS, Wi-Fi/MQTT)"]
    PAL --> MOCK["platform/mock/<br/>(Host Unit Test Backend)"]
```

---

## 9. FreeRTOS Integration

- USOS runs a dedicated low-to-medium priority **USOS Supervisor Task** (`usos_task`, statically allocated) that processes observation events from a bounded FreeRTOS queue (`usos_obs_queue`).
- Application tasks are **not** blocked by USOS health/telemetry processing; driver wrappers perform O(1) non-blocking queue pushes (`xQueueSend(..., 0)`).
- FreeRTOS `configUSE_TRACE_FACILITY`, `configGENERATE_RUN_TIME_STATS`, and `INCLUDE_uxTaskGetStackHighWaterMark` are enabled via ESP-IDF `sdkconfig` defaults for runtime observation.

---

## 10. Observation Architecture

The Observation Engine aggregates four event streams into normalized `usos_obs_event_t` records:
1. **Sensor Stream:** Value, latency, return code, timeout flag, missed-sample count.
2. **Hardware Stream:** Bus NACK/timeout counts, peripheral busy/lockup flags.
3. **Runtime Stream:** Periodic snapshot of task states, stack high-water marks, free heap, CPU %, TWDT alerts.
4. **USOS Self-Resource Stream:** USOS queue high-water mark, USOS task CPU %, USOS static RAM footprint.

---

## 11. Health Assessment Architecture

```mermaid
flowchart TD
    OBS["Normalized Observation"] --> FAC["Compute Factor Scores (0-100)<br/>• Comm Success Rate<br/>• Latency Score<br/>• Value Validity<br/>• Missing Samples"]
    FAC --> AGG["Weighted Sum → Component Score (0-100)"]
    AGG --> HYST{"Apply Hysteresis &<br/>Consecutive Thresholds"}
    HYST -->|"Score >= T_healthy"| H["HEALTHY"]
    HYST -->|"T_fault <= Score < T_healthy"| D["DEGRADED"]
    HYST -->|"Score < T_fault or Critical Fault"| F["FAULT"]
    F -->|"Recovery Initiated"| R["RECOVERY"]
    R -->|"Verification Passed"| H
    R -->|"Max Retries Exhausted"| F
```

- Both the **overall system health score** and **individual factor scores** are stored so the dashboard and logs explain *why* health dropped.

---

## 12. Fault Detection Architecture

The Fault Detection Engine evaluates incoming observations against deterministic rules:
- **Communication Fault:** `consecutive_errors >= N_err` or bus NACK/timeout.
- **Value Fault:** `NaN`, out of physical `[min_val, max_val]`, or stuck value (`variance == 0` over `K` samples when expected dynamic).
- **Timing Fault:** Driver latency `> timeout_ms` or missed expected sample window.
- **Runtime Fault:** Stack high-water mark `< stack_warn_bytes`, free heap `< heap_warn_bytes`, task starved, or TWDT trigger.

Detected faults are written to a fixed-size **Fault History Ring Buffer** and dispatched to the Recovery Engine.

---

## 13. Recovery Architecture

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> EXECUTING : Fault Detected (Tier=RETRY)
    EXECUTING --> VERIFYING : Action Succeeded
    EXECUTING --> COOLDOWN : Action Failed & Next Tier Available
    EXECUTING --> ISOLATED : Tiers or Budget Exhausted
    COOLDOWN --> EXECUTING : Cooldown Elapsed (Escalate Tier)
    COOLDOWN --> ISOLATED : Budget Exhausted
    VERIFYING --> IDLE : Required Fresh Good Obs Met (HEALTHY)
    VERIFYING --> COOLDOWN : Verify Failed or Timeout (Escalate Tier)
    ISOLATED --> [*] : Emit USOS_FAULT_COMPONENT_ISOLATED
```

- **5-Tier Bounded Escalation:** `RETRY` (up to `max_retries`) → `REINIT_DRIVER` (`reinit_fn`) → `RESET_HW` (`hw_reset_fn` or `usos_pal_bus_recover`) → `TASK_RESTART` (opt-in via `task_restart_safe` in both config & policy) → `ISOLATED`.
- **Recovery Budget:** Each component tracks a static sliding-window budget (`max_recoveries_per_window` within `window_ms`, wraparound-safe) and enforces `cooldown_ms` between recovery attempts to guarantee zero infinite recovery loops.

---

## 14. Adaptive Sampling Architecture

```mermaid
flowchart LR
    IN["Inputs:<br/>• Health State<br/>• Value Rate-of-Change<br/>• Fault History<br/>• CPU / Heap Pressure"] --> CHK{"adaptive_allowed<br/>== true?"}
    CHK -->|"No"| FIX["Keep required_rate_ms"]
    CHK -->|"Yes"| POL["Policy Evaluation"]
    POL -->|"Suspected FAULT"| DIAG["Diagnostic Sampling Mode<br/>(Fastest: min_rate_ms)"]
    POL -->|"DEGRADED Health"| FAST["Decrease Interval → min_rate_ms<br/>(Increase Frequency)"]
    POL -->|"Rapid Signal Change"| FAST2["Decrease Interval → min_rate_ms<br/>(Increase Frequency)"]
    POL -->|"HEALTHY + Stable"| SLOW["Increase Interval → max_rate_ms<br/>(Decrease Frequency)"]
    POL -->|"High CPU/Heap Pressure"| CAP["Throttle Non-Critical Sensors<br/>(Toward max_rate_ms)"]
    DIAG --> CLAMP["Clamp to [min_rate_ms, max_rate_ms]"]
    FAST --> CLAMP
    FAST2 --> CLAMP
    SLOW --> CLAMP
    CAP --> CLAMP
    CLAMP --> LOG["Update Registry + Log Adaptation Reason"]
```

- **Interval Semantics:** `min_rate_ms` is the **minimum interval** (fastest sampling), `max_rate_ms` is the **maximum interval** (slowest sampling), and `required_rate_ms` is the fixed interval when `adaptive_allowed == false`.
- **6-Mode State Machine (`src/adaptive/`):** `NORMAL`, `STABLE`, `HIGH_ACTIVITY`, `DIAGNOSTIC`, `RESOURCE_CONSTRAINED`, and `FIXED`, with hysteresis streaks, integer step-up/step-down adjustments, and a bounded `CONFIG_USOS_ADAPT_TRACE_SIZE` trace ring buffer.
- **Diagnostic Cache Control:** Cached sensors (`cache_enabled == true`) preserve pass-through default (`false`), track `cache_hits`/`cache_misses`, and support `usos_registry_invalidate_cache()` so diagnostic reads can bypass stale cache entries to reach the real driver.

- **3-Layer Driver Integration (`examples/baseline_sensors/main/drivers/`):** Layer 1 hardware drivers (`dht22_driver.c`, `bmp280_driver.c`, `hcsr04_driver.c`, `ldr_driver.c` using ESP-IDF HALs) → Layer 2 API facade (`DHT_Read`, `BMP280_ReadPressure`, `HCSR04_ReadDistance`, `LDR_ReadRaw` + `*_Reinit`) → Layer 3 USOS `--wrap` interception.

---

## 15. Resource Monitoring Architecture

USOS tracks its own overhead via the Resource Monitoring module:
- Static memory footprint (compile-time `sizeof` registry + buffers).
- `usos_obs_queue` and `usos_tel_queue` peak depth.
- `usos_task` CPU percentage and stack high-water mark.
- Telemetry packet count and bytes transmitted per interval.

---

## 16. Telemetry Architecture & 17. External Dashboard Architecture

```mermaid
flowchart LR
    subgraph ESP32["ESP32 (USOS)"]
        ENG["Core Engines"] --> Q["Bounded Telemetry Queue"]
        Q --> SER["JSON Serializer (Batch / Selective)"]
        SER --> MQC["ESP-MQTT Client"]
    end

    subgraph HOST["Host / Server"]
        BRK["MQTT Broker (Mosquitto)"]
        FAPI["FastAPI Service<br/>(MQTT Subscriber + REST + WebSocket)"]
        PG["PostgreSQL<br/>(Devices, Telemetry, Faults, Adaptations)"]
        REACT["React + Vite + Recharts Dashboard"]
    end

    MQC -->|"Wi-Fi / TCP"| BRK
    BRK --> FAPI
    FAPI --> PG
    PG --> FAPI
    FAPI -->|"REST / WS"| REACT
```

- **Backpressure Policy:** If `usos_tel_queue` is full (e.g., Wi-Fi down), oldest non-critical periodic snapshots are dropped while critical fault/recovery events are prioritized in a reserved slot or ring buffer.
- **Stage 7 Implementation:** Implemented across `src/telemetry/` (static `32`-slot priority queue, `1,536 B` bounded JSON batch serializer, non-blocking `esp-mqtt` + Wi-Fi STA client), `dashboard/backend/` (FastAPI + Paho MQTT + PostgreSQL/Alembic + WebSocket), and `dashboard/frontend/` (React + Vite + Tailwind + Recharts NOC dashboard). Full wire contract documented in [Telemetry_Specification.md](file:///d:/Projects/College/USOS/docs/design/Telemetry_Specification.md).

---

## 18. Internal Data Flow & 19. Event Flow

1. **Hot Path (Application Task):** Application calls sensor read → Integration wrapper captures timing/status → pushes small `usos_obs_event_t` (non-blocking) to `usos_obs_queue` → returns immediately.
2. **Middleware Path (USOS Task):** `usos_task` pops event → updates Sensor Registry → triggers Health Assessment → if abnormal, triggers Fault Detection → dispatches to Recovery Engine and Adaptive Engine → pushes compact event/snapshot to `usos_tel_queue`.
3. **Telemetry Path (MQTT Task):** `esp-mqtt` task asynchronously publishes queued payloads when connected.

---

## 20. Module Dependencies

- **Allowed Dependency Direction:** `Integration → Core Engines → PAL → FreeRTOS/HAL`.
- **Forbidden Dependencies:** Core Engines (`observation`, `reliability`, `adaptive`, `recovery`) must **never** include `freertos/*` or `driver/*` directly; all OS/HW access goes through `PAL`.

---

## 21. Memory Management Strategy

- **Static Allocation:** Sensor registry (`USOS_MAX_SENSORS`), fault ring buffer (`USOS_FAULT_HISTORY_SIZE`), observation queue, and USOS task TCB/stack are statically allocated at compile time.
- **Zero-Malloc Core:** Core reliability engines perform zero `malloc`/`free` calls during runtime operation.
- **Telemetry Buffers:** Fixed-size scratch buffer for JSON serialization.

---

## 22. Concurrency and Task Design

| Task / Context | Priority | Responsibility | Synchronization |
| :--- | :--- | :--- | :--- |
| **Application Tasks** | User-defined | Sensor reads & control logic | Non-blocking `xQueueSend(..., 0)` into USOS |
| **USOS Supervisor Task** | Low/Medium (below critical control) | Event processing, health, fault, recovery, adaptation | Owns registry; mutex only for shared wrapper cache |
| **Telemetry / MQTT Task** | Low | Wi-Fi/MQTT publishing | Consumes from `usos_tel_queue` |

---

## 23. Error Handling

- Internal USOS errors (e.g., queue full, invalid adapter config) increment internal diagnostic counters rather than crashing or halting the application.
- Invalid adapter configurations are caught via compile-time `static_assert`s wherever possible.

---

## 24. Security and Reliability Considerations

- **Dashboard/MQTT:** Support optional MQTT username/password and TLS configuration in `USOS_ADAPTER` for non-local deployments.
- **Watchdog Safety:** `usos_task` must never starve the idle task or hold bus mutexes indefinitely during recovery.

---

## 25. Architectural Limitations

1. Linker `--wrap` cannot intercept `static inline` functions or C++ virtual methods without explicit wrapper registration.
2. Adaptive sampling of application-driven loops requires either cached-read interception or USOS-managed timer/task polling.
3. Arbitrary FreeRTOS task restart is unsafe if the task holds dynamic memory or OS mutexes; hence task restart is strictly opt-in.

---

## 26. Frozen Stage 1 Decisions & Stage 2 Validation Gates

All Stage 1 architectural decisions are **frozen** in [ADR-001](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md), [ADR-002](file:///d:/Projects/College/USOS/docs/architecture/ADR-002-Core-Reliability-and-Telemetry-Design.md), and [STAGE_1_REVIEW.md](file:///d:/Projects/College/USOS/STAGE_1_REVIEW.md):

1. **Startup Mechanism (`-Wl,--wrap=app_main`) [Conditionally Approved]:** Must be proven in a minimal ESP-IDF build at the start of Stage 2 (ensuring queues/structures init before `usos_task`, no premature peripheral assumptions, single `__real_app_main()` call, and clear failure if unconfigured).
2. **Adaptive Wrapper Caching [Approved]:** **Pass-through by default** (`cache_enabled == false`); opt-in caching per compatible sensor, retaining original timestamp, marking cached/stale internally, and never returning cached data after a failed initial read unless explicitly permitted.
3. **CMake Symbol Registration (`usos_register_adapter(WRAP_SYMBOLS ...)`) [Concept Approved]:** Must propagate linker options to the final ESP-IDF executable and be validated in Stage 2 with one wrapped C function and one unwrapped function.

---

## 27. Phase 1 Extension Decisions (Stages 9–14 — Architecture Approved, Implementation Pending)

- **[ADR-003](docs/architecture/ADR-003-Scalable-Sensor-Abstraction-and-Multi-Channel-Model.md):** Establishes two-axis sensor categorization, capability bitmasks, static `USOS_MAX_CHANNELS = 8` multi-channel samples, Tier-2 instance-based dispatch for multi-instance/shared-bus sensors, and source-level compatibility.
- **[ADR-004](docs/architecture/ADR-004-Platform-Identity-and-PAL-Architecture.md):** Establishes `usos_platform_info_t` (explicit compile-time board + runtime MCU discovery), capability validation, and strict separation of RTOS, HW, Platform, and Telemetry Transport PALs under `platform/common/`, `platform/esp32/`, and `platform/mock/`.

---

## 28. Component Packaging & ZIP Distribution (`v1.0.0`)

USOS is packaged as a self-contained ESP-IDF component (`dist/USOS-v1.0.0.zip`) containing `CMakeLists.txt`, `idf_component.yml`, `Kconfig`, `LICENSE`, `cmake/`, `include/`, `src/`, `drivers/`, `platform/`, and `docs/{USOS_Installation_and_Integration_Guide.md,Supported_Platforms.md}`. Extracting it directly into `<App>/components/USOS/` enables independent ESP-IDF builds without referencing the development repository (verified via `D:\Projects\College\USOS_External_Validation\`, `0x3aef0` B `.bin`; see [USOS_Distribution_Validation_Report.md](docs/testing/USOS_Distribution_Validation_Report.md)).
