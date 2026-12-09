from datetime import datetime, timezone
from sqlalchemy import (
    Boolean,
    DateTime,
    Float,
    ForeignKey,
    Index,
    Integer,
    JSON,
    String,
    UniqueConstraint,
)
from sqlalchemy.orm import Mapped, mapped_column, relationship

from .database import Base


def utc_now() -> datetime:
    return datetime.now(timezone.utc)


class Device(Base):
    __tablename__ = "devices"

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), unique=True, index=True, nullable=False)
    board: Mapped[str] = mapped_column(String(32), default="UNKNOWN", nullable=False)
    fw_version: Mapped[str] = mapped_column(String(32), default="0.0.0", nullable=False)
    online: Mapped[bool] = mapped_column(Boolean, default=False, nullable=False)
    uptime_ms: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    latest_health_score: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    latest_health_state: Mapped[str] = mapped_column(String(16), default="HEALTHY", nullable=False)
    active_faults_count: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    last_seen_at: Mapped[datetime | None] = mapped_column(DateTime(timezone=True), nullable=True)
    created_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    updated_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, onupdate=utc_now, nullable=False)

    sensors: Mapped[list["SensorMetadata"]] = relationship(back_populates="device", cascade="all, delete-orphan")


class SensorMetadata(Base):
    __tablename__ = "sensor_metadata"
    __table_args__ = (
        UniqueConstraint("device_id", "sensor_id", name="uq_sensor_meta_device_sensor"),
        Index("ix_sensor_meta_device_idx", "device_id", "sensor_idx"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    sensor_idx: Mapped[int] = mapped_column(Integer, nullable=False)
    sensor_id: Mapped[str] = mapped_column(String(64), nullable=False)
    sensor_type: Mapped[str] = mapped_column(String(32), nullable=False)
    bus: Mapped[str] = mapped_column(String(16), nullable=False)
    pin_or_addr: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    min_ms: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    max_ms: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    req_ms: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    adaptive_allowed: Mapped[bool] = mapped_column(Boolean, default=True, nullable=False)
    cache_enabled: Mapped[bool] = mapped_column(Boolean, default=False, nullable=False)
    updated_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, onupdate=utc_now, nullable=False)

    device: Mapped["Device"] = relationship(back_populates="sensors")


class SensorTelemetry(Base):
    __tablename__ = "sensor_telemetry"
    __table_args__ = (
        UniqueConstraint("device_id", "seq", "sensor_id", name="uq_sensor_tel_dev_seq_sensor"),
        Index("ix_sensor_tel_dev_ts", "device_id", "received_at"),
        Index("ix_sensor_tel_dev_sensor_ts", "device_id", "sensor_id", "received_at"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    sensor_id: Mapped[str] = mapped_column(String(64), nullable=False)
    sensor_idx: Mapped[int] = mapped_column(Integer, nullable=False)
    seq: Mapped[int] = mapped_column(Integer, nullable=False)
    device_ts_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    received_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    value: Mapped[float] = mapped_column(Float, nullable=False)
    status_code: Mapped[int] = mapped_column(Integer, nullable=False)
    comm_ok: Mapped[bool] = mapped_column(Boolean, nullable=False)
    latency_us: Mapped[int] = mapped_column(Integer, nullable=False)
    interval_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    health_score: Mapped[int] = mapped_column(Integer, nullable=False)
    health_state: Mapped[str] = mapped_column(String(16), nullable=False)
    success_reads: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    error_reads: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    timeout_count: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    cache_hits: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    cache_misses: Mapped[int] = mapped_column(Integer, default=0, nullable=False)


class SystemHealthSnapshot(Base):
    __tablename__ = "system_health_snapshots"
    __table_args__ = (
        UniqueConstraint("device_id", "seq", name="uq_sys_health_dev_seq"),
        Index("ix_sys_health_dev_ts", "device_id", "received_at"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    seq: Mapped[int] = mapped_column(Integer, nullable=False)
    device_ts_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    received_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    score: Mapped[int] = mapped_column(Integer, nullable=False)
    state: Mapped[str] = mapped_column(String(16), nullable=False)
    degraded_count: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    faulted_count: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    factor_comm: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    factor_validity: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    factor_latency: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    factor_freshness: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    factor_runtime: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    factor_memory: Mapped[int] = mapped_column(Integer, default=100, nullable=False)
    components_json: Mapped[list[dict]] = mapped_column(JSON, default=list, nullable=False)


class RuntimeMetric(Base):
    __tablename__ = "runtime_metrics"
    __table_args__ = (
        UniqueConstraint("device_id", "seq", name="uq_runtime_dev_seq"),
        Index("ix_runtime_dev_ts", "device_id", "received_at"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    seq: Mapped[int] = mapped_column(Integer, nullable=False)
    device_ts_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    received_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    uptime_ms: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    task_count: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    cpu_pct: Mapped[float] = mapped_column(Float, default=0.0, nullable=False)
    free_heap: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    min_heap: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    usos_ram: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    obs_q_depth: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    obs_q_peak: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    obs_q_drops: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tel_q_depth: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tel_q_hwm: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tel_p_coal: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tel_p_drop: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tel_c_drop: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tel_stack_hwm: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    tasks_json: Mapped[list[dict]] = mapped_column(JSON, default=list, nullable=False)


class FaultEvent(Base):
    __tablename__ = "fault_events"
    __table_args__ = (
        UniqueConstraint("device_id", "seq", "component", "fault_type", name="uq_fault_dev_seq"),
        Index("ix_fault_dev_ts", "device_id", "received_at"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    seq: Mapped[int] = mapped_column(Integer, nullable=False)
    device_ts_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    received_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    component: Mapped[str] = mapped_column(String(64), nullable=False)
    component_id: Mapped[int] = mapped_column(Integer, nullable=False)
    fault_type: Mapped[str] = mapped_column(String(32), nullable=False)
    severity: Mapped[str] = mapped_column(String(16), nullable=False)
    status_code: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    context_value: Mapped[int] = mapped_column(Integer, default=0, nullable=False)


class RecoveryEvent(Base):
    __tablename__ = "recovery_events"
    __table_args__ = (
        UniqueConstraint("device_id", "seq", "component", "tier", "attempt", name="uq_rec_dev_seq"),
        Index("ix_rec_dev_ts", "device_id", "received_at"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    seq: Mapped[int] = mapped_column(Integer, nullable=False)
    device_ts_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    received_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    component: Mapped[str] = mapped_column(String(64), nullable=False)
    component_id: Mapped[int] = mapped_column(Integer, nullable=False)
    state: Mapped[str] = mapped_column(String(24), nullable=False)
    tier: Mapped[str] = mapped_column(String(24), nullable=False)
    fault_type: Mapped[str] = mapped_column(String(32), nullable=False)
    attempt: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    result: Mapped[str] = mapped_column(String(32), nullable=False)
    isolated: Mapped[bool] = mapped_column(Boolean, default=False, nullable=False)


class AdaptiveEvent(Base):
    __tablename__ = "adaptive_events"
    __table_args__ = (
        UniqueConstraint("device_id", "seq", "component", name="uq_adapt_dev_seq"),
        Index("ix_adapt_dev_ts", "device_id", "received_at"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), ForeignKey("devices.device_id", ondelete="CASCADE"), nullable=False)
    seq: Mapped[int] = mapped_column(Integer, nullable=False)
    device_ts_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    received_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, nullable=False)
    component: Mapped[str] = mapped_column(String(64), nullable=False)
    component_id: Mapped[int] = mapped_column(Integer, nullable=False)
    old_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    new_ms: Mapped[int] = mapped_column(Integer, nullable=False)
    old_mode: Mapped[str] = mapped_column(String(32), nullable=False)
    new_mode: Mapped[str] = mapped_column(String(32), nullable=False)
    reason: Mapped[str] = mapped_column(String(32), nullable=False)


class TelemetryIngestionStat(Base):
    __tablename__ = "telemetry_ingestion_stats"
    __table_args__ = (
        UniqueConstraint("device_id", "channel", name="uq_ingest_stat_dev_ch"),
    )

    id: Mapped[int] = mapped_column(Integer, primary_key=True, autoincrement=True)
    device_id: Mapped[str] = mapped_column(String(64), index=True, nullable=False)
    channel: Mapped[str] = mapped_column(String(32), nullable=False)
    messages_received: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    messages_valid: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    messages_rejected: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    duplicates_skipped: Mapped[int] = mapped_column(Integer, default=0, nullable=False)
    last_error: Mapped[str | None] = mapped_column(String(256), nullable=True)
    updated_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), default=utc_now, onupdate=utc_now, nullable=False)
