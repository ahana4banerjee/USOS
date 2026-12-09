from datetime import datetime
from typing import Any, Literal
from pydantic import BaseModel, ConfigDict, Field


# --- Incoming MQTT Payload Schemas ---

class SensorDescIn(BaseModel):
    idx: int = Field(ge=0)
    id: str = Field(min_length=1, max_length=64)
    type: str = Field(min_length=1, max_length=32)
    bus: str = Field(min_length=1, max_length=16)
    pin_or_addr: int = 0
    min_ms: int = 0
    max_ms: int = 0
    req_ms: int = 0
    adaptive: bool = True
    cache: bool = False


class RegisterPayload(BaseModel):
    schema_version: int = Field(alias="schema", default=1)
    device_id: str = Field(min_length=1, max_length=64)
    board: str = "ESP32"
    fw_version: str = "0.7.0"
    ts_ms: int = 0
    uptime_ms: int = 0
    sensors: list[SensorDescIn] = Field(default_factory=list)


class StatusPayload(BaseModel):
    schema_version: int = Field(alias="schema", default=1)
    device_id: str = Field(min_length=1, max_length=64)
    status: Literal["online", "offline"]
    ts_ms: int = 0


class SensorReadingIn(BaseModel):
    id: str = Field(min_length=1, max_length=64)
    idx: int = Field(ge=0)
    val: float
    rc: int
    comm_ok: bool
    lat_us: int = Field(ge=0)
    interval_ms: int = Field(ge=0)
    score: int = Field(ge=0, le=100)
    state: str
    ok_cnt: int = Field(ge=0, default=0)
    err_cnt: int = Field(ge=0, default=0)
    to_cnt: int = Field(ge=0, default=0)
    cache_hits: int = Field(ge=0, default=0)
    cache_misses: int = Field(ge=0, default=0)


class SensorsBatchPayload(BaseModel):
    schema_version: int = Field(alias="schema", default=1)
    device_id: str = Field(min_length=1, max_length=64)
    seq: int = Field(ge=1)
    ts_ms: int = Field(ge=0)
    prio: str = "PERIODIC"
    type: Literal["sensors_batch"] = "sensors_batch"
    items: list[SensorReadingIn] = Field(min_length=1)


class HealthFactorsIn(BaseModel):
    comm: int = Field(ge=0, le=100)
    validity: int = Field(ge=0, le=100)
    latency: int = Field(ge=0, le=100)
    freshness: int = Field(ge=0, le=100)
    runtime: int = Field(ge=0, le=100)
    memory: int = Field(ge=0, le=100)


class HealthComponentIn(BaseModel):
    id: str
    idx: int
    score: int = Field(ge=0, le=100)
    state: str
    faults: int = Field(ge=0, default=0)


class HealthPayload(BaseModel):
    schema_version: int = Field(alias="schema", default=1)
    device_id: str = Field(min_length=1, max_length=64)
    seq: int = Field(ge=1)
    ts_ms: int = Field(ge=0)
    prio: str = "PERIODIC"
    type: Literal["health"] = "health"
    score: int = Field(ge=0, le=100)
    state: str
    degraded: int = 0
    faulted: int = 0
    factors: HealthFactorsIn
    components: list[HealthComponentIn] = Field(default_factory=list)


class QueueStatIn(BaseModel):
    depth: int = 0
    peak: int = 0
    drops: int = 0


class TelQueueStatIn(BaseModel):
    depth: int = 0
    hwm: int = 0
    p_coal: int = 0
    p_drop: int = 0
    c_drop: int = 0
    stack_hwm: int = 0


class TaskInfoIn(BaseModel):
    name: str
    state: int
    cpu_pct: float
    hwm: int


class RuntimePayload(BaseModel):
    schema_version: int = Field(alias="schema", default=1)
    device_id: str = Field(min_length=1, max_length=64)
    seq: int = Field(ge=1)
    ts_ms: int = Field(ge=0)
    prio: str = "PERIODIC"
    type: Literal["runtime"] = "runtime"
    uptime_ms: int = 0
    task_count: int = 0
    cpu_pct: float = 0.0
    free_heap: int = 0
    min_heap: int = 0
    usos_ram: int = 0
    obs_q: QueueStatIn = Field(default_factory=QueueStatIn)
    tel_q: TelQueueStatIn = Field(default_factory=TelQueueStatIn)
    tasks: list[TaskInfoIn] = Field(default_factory=list)


class EventsBatchPayload(BaseModel):
    schema_version: int = Field(alias="schema", default=1)
    device_id: str = Field(min_length=1, max_length=64)
    seq: int = Field(ge=1)
    ts_ms: int = Field(ge=0)
    prio: str = "CRITICAL"
    type: Literal["events_batch"] = "events_batch"
    events: list[dict[str, Any]] = Field(min_length=1)


# --- Outgoing REST Response Schemas ---

class DeviceOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    device_id: str
    board: str
    fw_version: str
    online: bool
    uptime_ms: int
    latest_health_score: int
    latest_health_state: str
    active_faults_count: int
    last_seen_at: datetime | None


class SensorMetadataOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    sensor_idx: int
    sensor_id: str
    sensor_type: str
    bus: str
    pin_or_addr: int
    min_ms: int
    max_ms: int
    req_ms: int
    adaptive_allowed: bool
    cache_enabled: bool


class SensorTelemetryOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: int
    device_id: str
    sensor_id: str
    sensor_idx: int
    seq: int
    device_ts_ms: int
    received_at: datetime
    value: float
    status_code: int
    comm_ok: bool
    latency_us: int
    interval_ms: int
    health_score: int
    health_state: str
    success_reads: int
    error_reads: int
    timeout_count: int
    cache_hits: int
    cache_misses: int


class SystemHealthOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: int
    device_id: str
    seq: int
    device_ts_ms: int
    received_at: datetime
    score: int
    state: str
    degraded_count: int
    faulted_count: int
    factor_comm: int
    factor_validity: int
    factor_latency: int
    factor_freshness: int
    factor_runtime: int
    factor_memory: int
    components_json: list[dict[str, Any]]


class RuntimeMetricOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: int
    device_id: str
    seq: int
    device_ts_ms: int
    received_at: datetime
    uptime_ms: int
    task_count: int
    cpu_pct: float
    free_heap: int
    min_heap: int
    usos_ram: int
    obs_q_depth: int
    obs_q_peak: int
    obs_q_drops: int
    tel_q_depth: int
    tel_q_hwm: int
    tel_p_coal: int
    tel_p_drop: int
    tel_c_drop: int
    tel_stack_hwm: int
    tasks_json: list[dict[str, Any]]


class FaultEventOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: int
    device_id: str
    seq: int
    device_ts_ms: int
    received_at: datetime
    component: str
    component_id: int
    fault_type: str
    severity: str
    status_code: int
    context_value: int


class RecoveryEventOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: int
    device_id: str
    seq: int
    device_ts_ms: int
    received_at: datetime
    component: str
    component_id: int
    state: str
    tier: str
    fault_type: str
    attempt: int
    result: str
    isolated: bool


class AdaptiveEventOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: int
    device_id: str
    seq: int
    device_ts_ms: int
    received_at: datetime
    component: str
    component_id: int
    old_ms: int
    new_ms: int
    old_mode: str
    new_mode: str
    reason: str


class IngestionStatOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    device_id: str
    channel: str
    messages_received: int
    messages_valid: int
    messages_rejected: int
    duplicates_skipped: int
    last_error: str | None
    updated_at: datetime
