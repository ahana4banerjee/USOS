# USOS Stage 7 — Telemetry Event Model, Queue Policy, MQTT Topics & JSON Schema

**Document Version:** 1.0.0  
**Status:** Stage 7 Design Specification  
**References:** [ADR-002](file:///d:/Projects/College/USOS/docs/architecture/ADR-002-Core-Reliability-and-Telemetry-Design.md) | [API_Specification.md](file:///d:/Projects/College/USOS/docs/design/API_Specification.md) (`IF-004`) | [SRS.md](file:///d:/Projects/College/USOS/SRS.md) (`TEL-001`–`TEL-004`, `FR-004`)

---

## 1. Architectural Invariant (Offline Autonomy)

Telemetry is a **strictly optional, non-blocking reporting layer**.
- Core Observation, Health Assessment, Fault Detection, Recovery, and Adaptive Sampling **never** wait on Wi-Fi, DNS, TCP, or MQTT.
- Telemetry initialization failure or network disconnection **never** blocks `usos_supervisor_task` or `app_main()`.
- All telemetry queue structures and JSON serialization buffers are **statically allocated** with fixed compile-time bounds (zero `malloc`/`free` in the telemetry hot path).

---

## 2. Embedded Telemetry Event Model

### 2.1 Event Priority Classes

| Priority | Enum | Behavior Under Queue Pressure / Disconnect |
|---|---|---|
| **Critical** | `USOS_TEL_PRIO_CRITICAL` | Preserved preferentially. Never evicted for periodic events. If the queue is full of critical events, the newest critical event is dropped and `critical_drops` is incremented. |
| **Periodic** | `USOS_TEL_PRIO_PERIODIC` | Coalesced/evicted oldest-first when the queue is full or disconnected, freeing space for incoming critical events or fresher snapshots. |

### 2.2 Event Types (`usos_tel_event_type_t`)

| Event Type | Priority | Topic Target | Source Module |
|---|---|---|---|
| `USOS_TEL_EV_DEVICE_META` | `CRITICAL` | `register` | `usos_registry` |
| `USOS_TEL_EV_SENSOR_SNAPSHOT` | `PERIODIC` | `sensors` | `usos_observation` + `usos_registry` + `usos_health_engine` + `usos_adaptive` |
| `USOS_TEL_EV_HEALTH_SNAPSHOT` | `PERIODIC` | `health` | `usos_health_engine` |
| `USOS_TEL_EV_HEALTH_TRANSITION` | `CRITICAL` | `events` | `usos_health_engine` |
| `USOS_TEL_EV_RUNTIME_SNAPSHOT` | `PERIODIC` | `runtime` | `usos_observation` (`runtime` + `resource` + `telemetry_self`) |
| `USOS_TEL_EV_FAULT` | `CRITICAL` | `events` | `usos_fault_history` |
| `USOS_TEL_EV_RECOVERY` | `CRITICAL` | `events` | `usos_recovery` |
| `USOS_TEL_EV_ADAPTIVE` | `CRITICAL` | `events` | `usos_adaptive` |

### 2.3 Fixed-Size Event Structure (`usos_tel_event_t`)

Each queued item is a fixed-size tagged union (`<= 128` bytes, no heap pointers) containing:
- `uint32_t seq` — monotonic per-device sequence number assigned at enqueue time.
- `uint32_t timestamp_ms` — `usos_pal_tick_ms()` at event creation.
- `uint8_t type` — `usos_tel_event_type_t`.
- `uint8_t priority` — `usos_tel_priority_t`.
- `uint8_t component_id` — sensor index (`0..USOS_MAX_SENSORS-1`), bus ID, or `0xFF` (system).
- `union data` — compact snapshot payload for `sensor`, `health`, `runtime`, `fault`, `recovery`, or `adaptive`.

---

## 3. Bounded Queue & Backpressure Policy

- **Capacity:** `CONFIG_USOS_TEL_QUEUE_LEN` (default `32`, range `8..128`).
- **Storage:** Static ring buffer guarded by a static mutex/critical section (`usos_tel_queue`).
- **Insertion Rules (`usos_tel_queue_push`):**
  1. **Coalescing for Periodic Snapshots:** If an incoming `PERIODIC` event matches an existing queued `PERIODIC` event of the same `(type, component_id)` (e.g., an older `SENSOR_SNAPSHOT` for `dht_main` or an older `RUNTIME_SNAPSHOT`), the older entry is updated in-place and `periodic_coalesced` is incremented.
  2. **Queue Full + Incoming `CRITICAL`:** Scan for the oldest `PERIODIC` entry in the queue; if found, evict it (`periodic_dropped++`) and insert the `CRITICAL` event. If all slots hold `CRITICAL` events, drop the incoming event (`critical_dropped++`) without blocking.
  3. **Queue Full + Incoming `PERIODIC`:** Drop the oldest `PERIODIC` entry (`periodic_dropped++`) and append the fresher snapshot, or drop incoming if all slots are `CRITICAL`.
- **Self-Monitoring Metrics (`usos_tel_stats_t`):**
  - `queue_depth`, `queue_capacity`, `queue_high_water`
  - `events_enqueued`, `batches_published`, `publish_failures`
  - `periodic_coalesced`, `periodic_dropped`, `critical_dropped`
  - `mqtt_connected`, `reconnect_count`

---

## 4. MQTT Topic Hierarchy (`IF-004`)

All topics are rooted at `usos/<device_id>/`:

| Topic | QoS | Retain | Rate / Trigger | Purpose |
|---|---|---|---|---|
| `usos/<device_id>/status` | 1 | `true` | Boot & LWT | Device online/offline state (`{"status":"online"}` / LWT `{"status":"offline"}`) |
| `usos/<device_id>/register` | 1 | `true` | Boot + MQTT connect | Device metadata (`board`, `fw_version`, `uptime_ms`) and registered sensor descriptors |
| `usos/<device_id>/sensors` | 0 | `false` | Periodic batch (`CONFIG_USOS_TEL_PUBLISH_PERIOD_MS`) | Batched per-sensor readings, return codes, latency, health, interval, counters, cache hits/misses |
| `usos/<device_id>/health` | 0 | `false` | Periodic batch | System health score/state, 6 factor scores, degraded/faulted counts, component summary |
| `usos/<device_id>/runtime` | 0 | `false` | Periodic batch | FreeRTOS task list/states/CPU/stack HWM, heap, USOS static RAM, obs & tel queue stats |
| `usos/<device_id>/events` | 1 | `false` | Immediate / high-priority batch | Critical events: `fault`, `recovery`, `health_transition`, `adaptive` |

---

## 5. JSON Payload Schemas

Every published MQTT message is serialized into a bounded static buffer (`CONFIG_USOS_TEL_JSON_BUF_SIZE`, default `1536` bytes). If a batch would exceed the buffer, the serializer flushes the current batch and starts the next batch safely without truncation or buffer overflow.

### 5.1 `usos/<device_id>/register`

```json
{
  "schema": 1,
  "device_id": "esp32-baseline-01",
  "board": "ESP32",
  "fw_version": "0.7.0",
  "ts_ms": 1200,
  "uptime_ms": 1200,
  "sensors": [
    {
      "idx": 0,
      "id": "dht_main",
      "type": "DHT22",
      "bus": "GPIO",
      "pin_or_addr": 4,
      "min_ms": 2000,
      "max_ms": 10000,
      "req_ms": 0,
      "adaptive": true,
      "cache": false
    }
  ]
}
```

### 5.2 `usos/<device_id>/sensors` (Batched)

```json
{
  "schema": 1,
  "device_id": "esp32-baseline-01",
  "seq": 42,
  "ts_ms": 15000,
  "prio": "PERIODIC",
  "type": "sensors_batch",
  "items": [
    {
      "id": "dht_main",
      "idx": 0,
      "val": 24.5,
      "rc": 0,
      "comm_ok": true,
      "lat_us": 4120,
      "interval_ms": 2500,
      "score": 100,
      "state": "HEALTHY",
      "ok_cnt": 8,
      "err_cnt": 0,
      "to_cnt": 0,
      "cache_hits": 0,
      "cache_misses": 8
    }
  ]
}
```

### 5.3 `usos/<device_id>/health`

```json
{
  "schema": 1,
  "device_id": "esp32-baseline-01",
  "seq": 43,
  "ts_ms": 15000,
  "prio": "PERIODIC",
  "type": "health",
  "score": 88,
  "state": "DEGRADED",
  "degraded": 1,
  "faulted": 0,
  "factors": {
    "comm": 75,
    "validity": 100,
    "latency": 100,
    "freshness": 100,
    "runtime": 100,
    "memory": 100
  },
  "components": [
    { "id": "dht_main", "idx": 0, "score": 100, "state": "HEALTHY", "faults": 0 }
  ]
}
```

### 5.4 `usos/<device_id>/runtime`

```json
{
  "schema": 1,
  "device_id": "esp32-baseline-01",
  "seq": 44,
  "ts_ms": 15000,
  "prio": "PERIODIC",
  "type": "runtime",
  "uptime_ms": 15000,
  "task_count": 7,
  "cpu_pct": 1.8,
  "free_heap": 258400,
  "min_heap": 251200,
  "usos_ram": 12480,
  "obs_q": { "depth": 0, "peak": 3, "drops": 0 },
  "tel_q": { "depth": 1, "hwm": 4, "p_coal": 0, "p_drop": 0, "c_drop": 0 },
  "tasks": [
    { "name": "usos_task", "state": 2, "cpu_pct": 0.4, "hwm": 1668 }
  ]
}
```

### 5.5 `usos/<device_id>/events` (Batched Critical/Transition Events)

```json
{
  "schema": 1,
  "device_id": "esp32-baseline-01",
  "seq": 45,
  "ts_ms": 15250,
  "prio": "CRITICAL",
  "type": "events_batch",
  "events": [
    {
      "kind": "FAULT",
      "seq": 44,
      "ts_ms": 15240,
      "comp": "bmp_env",
      "comp_id": 1,
      "fault": "COMM_FAILURE",
      "sev": "ERROR",
      "rc": -1,
      "ctx": 3
    },
    {
      "kind": "RECOVERY",
      "seq": 45,
      "ts_ms": 15245,
      "comp": "bmp_env",
      "comp_id": 1,
      "state": "EXECUTING",
      "tier": "RETRY",
      "attempt": 1,
      "result": "FAILED",
      "isolated": false
    },
    {
      "kind": "ADAPTIVE",
      "seq": 46,
      "ts_ms": 15248,
      "comp": "dht_main",
      "comp_id": 0,
      "old_ms": 2000,
      "new_ms": 2500,
      "old_mode": "NORMAL",
      "new_mode": "STABLE",
      "reason": "STABLE_SIGNAL"
    }
  ]
}
```

### 5.6 `usos/<device_id>/status` (LWT / Online)

```json
{
  "schema": 1,
  "device_id": "esp32-baseline-01",
  "status": "online",
  "ts_ms": 1200
}
```
*(MQTT Last Will & Testament publishes `{"schema":1,"device_id":"esp32-baseline-01","status":"offline"}` with `retain=true`.)*
