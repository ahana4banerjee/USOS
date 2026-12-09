"""initial usos telemetry schema

Revision ID: 0001_initial_schema
Revises:
Create Date: 2026-12-09
"""
from alembic import op
import sqlalchemy as sa

revision = "0001_initial_schema"
down_revision = None
branch_labels = None
depends_on = None


def upgrade() -> None:
    op.create_table(
        "devices",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("board", sa.String(length=32), nullable=False),
        sa.Column("fw_version", sa.String(length=32), nullable=False),
        sa.Column("online", sa.Boolean(), nullable=False),
        sa.Column("uptime_ms", sa.Integer(), nullable=False),
        sa.Column("latest_health_score", sa.Integer(), nullable=False),
        sa.Column("latest_health_state", sa.String(length=16), nullable=False),
        sa.Column("active_faults_count", sa.Integer(), nullable=False),
        sa.Column("last_seen_at", sa.DateTime(timezone=True), nullable=True),
        sa.Column("created_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("updated_at", sa.DateTime(timezone=True), nullable=False),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id"),
    )
    op.create_index("ix_devices_device_id", "devices", ["device_id"], unique=True)

    op.create_table(
        "sensor_metadata",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("sensor_idx", sa.Integer(), nullable=False),
        sa.Column("sensor_id", sa.String(length=64), nullable=False),
        sa.Column("sensor_type", sa.String(length=32), nullable=False),
        sa.Column("bus", sa.String(length=16), nullable=False),
        sa.Column("pin_or_addr", sa.Integer(), nullable=False),
        sa.Column("min_ms", sa.Integer(), nullable=False),
        sa.Column("max_ms", sa.Integer(), nullable=False),
        sa.Column("req_ms", sa.Integer(), nullable=False),
        sa.Column("adaptive_allowed", sa.Boolean(), nullable=False),
        sa.Column("cache_enabled", sa.Boolean(), nullable=False),
        sa.Column("updated_at", sa.DateTime(timezone=True), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "sensor_id", name="uq_sensor_meta_device_sensor"),
    )
    op.create_index("ix_sensor_meta_device_idx", "sensor_metadata", ["device_id", "sensor_idx"])

    op.create_table(
        "sensor_telemetry",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("sensor_id", sa.String(length=64), nullable=False),
        sa.Column("sensor_idx", sa.Integer(), nullable=False),
        sa.Column("seq", sa.Integer(), nullable=False),
        sa.Column("device_ts_ms", sa.Integer(), nullable=False),
        sa.Column("received_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("value", sa.Float(), nullable=False),
        sa.Column("status_code", sa.Integer(), nullable=False),
        sa.Column("comm_ok", sa.Boolean(), nullable=False),
        sa.Column("latency_us", sa.Integer(), nullable=False),
        sa.Column("interval_ms", sa.Integer(), nullable=False),
        sa.Column("health_score", sa.Integer(), nullable=False),
        sa.Column("health_state", sa.String(length=16), nullable=False),
        sa.Column("success_reads", sa.Integer(), nullable=False),
        sa.Column("error_reads", sa.Integer(), nullable=False),
        sa.Column("timeout_count", sa.Integer(), nullable=False),
        sa.Column("cache_hits", sa.Integer(), nullable=False),
        sa.Column("cache_misses", sa.Integer(), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "seq", "sensor_id", name="uq_sensor_tel_dev_seq_sensor"),
    )
    op.create_index("ix_sensor_tel_dev_ts", "sensor_telemetry", ["device_id", "received_at"])
    op.create_index("ix_sensor_tel_dev_sensor_ts", "sensor_telemetry", ["device_id", "sensor_id", "received_at"])

    op.create_table(
        "system_health_snapshots",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("seq", sa.Integer(), nullable=False),
        sa.Column("device_ts_ms", sa.Integer(), nullable=False),
        sa.Column("received_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("score", sa.Integer(), nullable=False),
        sa.Column("state", sa.String(length=16), nullable=False),
        sa.Column("degraded_count", sa.Integer(), nullable=False),
        sa.Column("faulted_count", sa.Integer(), nullable=False),
        sa.Column("factor_comm", sa.Integer(), nullable=False),
        sa.Column("factor_validity", sa.Integer(), nullable=False),
        sa.Column("factor_latency", sa.Integer(), nullable=False),
        sa.Column("factor_freshness", sa.Integer(), nullable=False),
        sa.Column("factor_runtime", sa.Integer(), nullable=False),
        sa.Column("factor_memory", sa.Integer(), nullable=False),
        sa.Column("components_json", sa.JSON(), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "seq", name="uq_sys_health_dev_seq"),
    )
    op.create_index("ix_sys_health_dev_ts", "system_health_snapshots", ["device_id", "received_at"])

    op.create_table(
        "runtime_metrics",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("seq", sa.Integer(), nullable=False),
        sa.Column("device_ts_ms", sa.Integer(), nullable=False),
        sa.Column("received_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("uptime_ms", sa.Integer(), nullable=False),
        sa.Column("task_count", sa.Integer(), nullable=False),
        sa.Column("cpu_pct", sa.Float(), nullable=False),
        sa.Column("free_heap", sa.Integer(), nullable=False),
        sa.Column("min_heap", sa.Integer(), nullable=False),
        sa.Column("usos_ram", sa.Integer(), nullable=False),
        sa.Column("obs_q_depth", sa.Integer(), nullable=False),
        sa.Column("obs_q_peak", sa.Integer(), nullable=False),
        sa.Column("obs_q_drops", sa.Integer(), nullable=False),
        sa.Column("tel_q_depth", sa.Integer(), nullable=False),
        sa.Column("tel_q_hwm", sa.Integer(), nullable=False),
        sa.Column("tel_p_coal", sa.Integer(), nullable=False),
        sa.Column("tel_p_drop", sa.Integer(), nullable=False),
        sa.Column("tel_c_drop", sa.Integer(), nullable=False),
        sa.Column("tel_stack_hwm", sa.Integer(), nullable=False),
        sa.Column("tasks_json", sa.JSON(), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "seq", name="uq_runtime_dev_seq"),
    )
    op.create_index("ix_runtime_dev_ts", "runtime_metrics", ["device_id", "received_at"])

    op.create_table(
        "fault_events",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("seq", sa.Integer(), nullable=False),
        sa.Column("device_ts_ms", sa.Integer(), nullable=False),
        sa.Column("received_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("component", sa.String(length=64), nullable=False),
        sa.Column("component_id", sa.Integer(), nullable=False),
        sa.Column("fault_type", sa.String(length=32), nullable=False),
        sa.Column("severity", sa.String(length=16), nullable=False),
        sa.Column("status_code", sa.Integer(), nullable=False),
        sa.Column("context_value", sa.Integer(), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "seq", "component", "fault_type", name="uq_fault_dev_seq"),
    )
    op.create_index("ix_fault_dev_ts", "fault_events", ["device_id", "received_at"])

    op.create_table(
        "recovery_events",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("seq", sa.Integer(), nullable=False),
        sa.Column("device_ts_ms", sa.Integer(), nullable=False),
        sa.Column("received_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("component", sa.String(length=64), nullable=False),
        sa.Column("component_id", sa.Integer(), nullable=False),
        sa.Column("state", sa.String(length=24), nullable=False),
        sa.Column("tier", sa.String(length=24), nullable=False),
        sa.Column("fault_type", sa.String(length=32), nullable=False),
        sa.Column("attempt", sa.Integer(), nullable=False),
        sa.Column("result", sa.String(length=32), nullable=False),
        sa.Column("isolated", sa.Boolean(), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "seq", "component", "tier", "attempt", name="uq_rec_dev_seq"),
    )
    op.create_index("ix_rec_dev_ts", "recovery_events", ["device_id", "received_at"])

    op.create_table(
        "adaptive_events",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("seq", sa.Integer(), nullable=False),
        sa.Column("device_ts_ms", sa.Integer(), nullable=False),
        sa.Column("received_at", sa.DateTime(timezone=True), nullable=False),
        sa.Column("component", sa.String(length=64), nullable=False),
        sa.Column("component_id", sa.Integer(), nullable=False),
        sa.Column("old_ms", sa.Integer(), nullable=False),
        sa.Column("new_ms", sa.Integer(), nullable=False),
        sa.Column("old_mode", sa.String(length=32), nullable=False),
        sa.Column("new_mode", sa.String(length=32), nullable=False),
        sa.Column("reason", sa.String(length=32), nullable=False),
        sa.ForeignKeyConstraint(["device_id"], ["devices.device_id"], ondelete="CASCADE"),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "seq", "component", name="uq_adapt_dev_seq"),
    )
    op.create_index("ix_adapt_dev_ts", "adaptive_events", ["device_id", "received_at"])

    op.create_table(
        "telemetry_ingestion_stats",
        sa.Column("id", sa.Integer(), autoincrement=True, nullable=False),
        sa.Column("device_id", sa.String(length=64), nullable=False),
        sa.Column("channel", sa.String(length=32), nullable=False),
        sa.Column("messages_received", sa.Integer(), nullable=False),
        sa.Column("messages_valid", sa.Integer(), nullable=False),
        sa.Column("messages_rejected", sa.Integer(), nullable=False),
        sa.Column("duplicates_skipped", sa.Integer(), nullable=False),
        sa.Column("last_error", sa.String(length=256), nullable=True),
        sa.Column("updated_at", sa.DateTime(timezone=True), nullable=False),
        sa.PrimaryKeyConstraint("id"),
        sa.UniqueConstraint("device_id", "channel", name="uq_ingest_stat_dev_ch"),
    )
    op.create_index("ix_ingest_stats_device", "telemetry_ingestion_stats", ["device_id"])


def downgrade() -> None:
    for tbl in [
        "telemetry_ingestion_stats",
        "adaptive_events",
        "recovery_events",
        "fault_events",
        "runtime_metrics",
        "system_health_snapshots",
        "sensor_telemetry",
        "sensor_metadata",
        "devices",
    ]:
        op.drop_table(tbl)
