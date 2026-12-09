from datetime import datetime
from fastapi import APIRouter, Depends, HTTPException, Query
from sqlalchemy import desc
from sqlalchemy.orm import Session

from ..database import get_db
from ..models import (
    AdaptiveEvent,
    Device,
    FaultEvent,
    RecoveryEvent,
    RuntimeMetric,
    SensorMetadata,
    SensorTelemetry,
    SystemHealthSnapshot,
    TelemetryIngestionStat,
)
from ..mqtt_subscriber import mqtt_subscriber
from ..schemas import (
    AdaptiveEventOut,
    DeviceOut,
    FaultEventOut,
    IngestionStatOut,
    RecoveryEventOut,
    RuntimeMetricOut,
    SensorMetadataOut,
    SensorTelemetryOut,
    SystemHealthOut,
)

router = APIRouter(prefix="/api", tags=["usos"])


def _require_device(db: Session, device_id: str) -> Device:
    dev = db.query(Device).filter(Device.device_id == device_id).one_or_none()
    if dev is None:
        raise HTTPException(status_code=404, detail=f"Device '{device_id}' not found")
    return dev


def _apply_time_filter(query, col, start_ts: datetime | None, end_ts: datetime | None):
    if start_ts is not None:
        query = query.filter(col >= start_ts)
    if end_ts is not None:
        query = query.filter(col <= end_ts)
    return query


@router.get("/health")
def backend_health():
    return {"status": "ok", "mqtt_connected": mqtt_subscriber.connected}


@router.get("/system/overview")
def system_overview(db: Session = Depends(get_db)):
    devices = db.query(Device).order_by(Device.device_id.asc()).all()
    total_devices = len(devices)
    online_devices = sum(1 for d in devices if d.online)
    avg_health = (
        round(sum(d.latest_health_score for d in devices) / total_devices, 1)
        if total_devices > 0
        else 100.0
    )
    total_faults = db.query(FaultEvent).count()
    total_recoveries = db.query(RecoveryEvent).count()
    total_adaptations = db.query(AdaptiveEvent).count()

    return {
        "mqtt_connected": mqtt_subscriber.connected,
        "total_devices": total_devices,
        "online_devices": online_devices,
        "avg_health_score": avg_health,
        "total_faults": total_faults,
        "total_recoveries": total_recoveries,
        "total_adaptations": total_adaptations,
        "devices": [DeviceOut.model_validate(d).model_dump() for d in devices],
    }


@router.get("/devices", response_model=list[DeviceOut])
def list_devices(db: Session = Depends(get_db)):
    return db.query(Device).order_by(Device.device_id.asc()).all()


@router.get("/devices/{device_id}")
def get_device(device_id: str, db: Session = Depends(get_db)):
    dev = _require_device(db, device_id)
    meta = (
        db.query(SensorMetadata)
        .filter(SensorMetadata.device_id == device_id)
        .order_by(SensorMetadata.sensor_idx.asc())
        .all()
    )
    return {
        "device": DeviceOut.model_validate(dev).model_dump(),
        "sensors": [SensorMetadataOut.model_validate(m).model_dump() for m in meta],
    }


@router.get("/devices/{device_id}/health", response_model=list[SystemHealthOut])
def get_device_health(
    device_id: str,
    limit: int = Query(default=50, ge=1, le=500),
    offset: int = Query(default=0, ge=0),
    start_ts: datetime | None = Query(default=None),
    end_ts: datetime | None = Query(default=None),
    db: Session = Depends(get_db),
):
    _require_device(db, device_id)
    q = db.query(SystemHealthSnapshot).filter(SystemHealthSnapshot.device_id == device_id)
    q = _apply_time_filter(q, SystemHealthSnapshot.received_at, start_ts, end_ts)
    return q.order_by(desc(SystemHealthSnapshot.id)).offset(offset).limit(limit).all()


@router.get("/devices/{device_id}/sensors")
def get_device_sensors(
    device_id: str,
    sensor_id: str | None = Query(default=None),
    limit: int = Query(default=100, ge=1, le=1000),
    offset: int = Query(default=0, ge=0),
    start_ts: datetime | None = Query(default=None),
    end_ts: datetime | None = Query(default=None),
    db: Session = Depends(get_db),
):
    _require_device(db, device_id)
    meta = (
        db.query(SensorMetadata)
        .filter(SensorMetadata.device_id == device_id)
        .order_by(SensorMetadata.sensor_idx.asc())
        .all()
    )
    q = db.query(SensorTelemetry).filter(SensorTelemetry.device_id == device_id)
    if sensor_id is not None:
        q = q.filter(SensorTelemetry.sensor_id == sensor_id)
    q = _apply_time_filter(q, SensorTelemetry.received_at, start_ts, end_ts)
    history = q.order_by(desc(SensorTelemetry.id)).offset(offset).limit(limit).all()

    latest_by_sensor: dict[str, dict] = {}
    for m in meta:
        row = (
            db.query(SensorTelemetry)
            .filter(SensorTelemetry.device_id == device_id, SensorTelemetry.sensor_id == m.sensor_id)
            .order_by(desc(SensorTelemetry.id))
            .first()
        )
        if row is not None:
            latest_by_sensor[m.sensor_id] = SensorTelemetryOut.model_validate(row).model_dump()

    return {
        "metadata": [SensorMetadataOut.model_validate(m).model_dump() for m in meta],
        "latest": latest_by_sensor,
        "history": [SensorTelemetryOut.model_validate(r).model_dump() for r in history],
    }


@router.get("/devices/{device_id}/runtime", response_model=list[RuntimeMetricOut])
def get_device_runtime(
    device_id: str,
    limit: int = Query(default=50, ge=1, le=500),
    offset: int = Query(default=0, ge=0),
    start_ts: datetime | None = Query(default=None),
    end_ts: datetime | None = Query(default=None),
    db: Session = Depends(get_db),
):
    _require_device(db, device_id)
    q = db.query(RuntimeMetric).filter(RuntimeMetric.device_id == device_id)
    q = _apply_time_filter(q, RuntimeMetric.received_at, start_ts, end_ts)
    return q.order_by(desc(RuntimeMetric.id)).offset(offset).limit(limit).all()


@router.get("/devices/{device_id}/faults", response_model=list[FaultEventOut])
def get_device_faults(
    device_id: str,
    limit: int = Query(default=100, ge=1, le=500),
    offset: int = Query(default=0, ge=0),
    start_ts: datetime | None = Query(default=None),
    end_ts: datetime | None = Query(default=None),
    db: Session = Depends(get_db),
):
    _require_device(db, device_id)
    q = db.query(FaultEvent).filter(FaultEvent.device_id == device_id)
    q = _apply_time_filter(q, FaultEvent.received_at, start_ts, end_ts)
    return q.order_by(desc(FaultEvent.id)).offset(offset).limit(limit).all()


@router.get("/devices/{device_id}/recovery", response_model=list[RecoveryEventOut])
def get_device_recovery(
    device_id: str,
    limit: int = Query(default=100, ge=1, le=500),
    offset: int = Query(default=0, ge=0),
    start_ts: datetime | None = Query(default=None),
    end_ts: datetime | None = Query(default=None),
    db: Session = Depends(get_db),
):
    _require_device(db, device_id)
    q = db.query(RecoveryEvent).filter(RecoveryEvent.device_id == device_id)
    q = _apply_time_filter(q, RecoveryEvent.received_at, start_ts, end_ts)
    return q.order_by(desc(RecoveryEvent.id)).offset(offset).limit(limit).all()


@router.get("/devices/{device_id}/adaptive", response_model=list[AdaptiveEventOut])
def get_device_adaptive(
    device_id: str,
    limit: int = Query(default=100, ge=1, le=500),
    offset: int = Query(default=0, ge=0),
    start_ts: datetime | None = Query(default=None),
    end_ts: datetime | None = Query(default=None),
    db: Session = Depends(get_db),
):
    _require_device(db, device_id)
    q = db.query(AdaptiveEvent).filter(AdaptiveEvent.device_id == device_id)
    q = _apply_time_filter(q, AdaptiveEvent.received_at, start_ts, end_ts)
    return q.order_by(desc(AdaptiveEvent.id)).offset(offset).limit(limit).all()


@router.get("/devices/{device_id}/telemetry")
def get_device_telemetry_stats(device_id: str, db: Session = Depends(get_db)):
    _require_device(db, device_id)
    stats = (
        db.query(TelemetryIngestionStat)
        .filter(TelemetryIngestionStat.device_id == device_id)
        .order_by(TelemetryIngestionStat.channel.asc())
        .all()
    )
    latest_rt = (
        db.query(RuntimeMetric)
        .filter(RuntimeMetric.device_id == device_id)
        .order_by(desc(RuntimeMetric.id))
        .first()
    )
    return {
        "mqtt_connected": mqtt_subscriber.connected,
        "ingestion_stats": [IngestionStatOut.model_validate(s).model_dump() for s in stats],
        "latest_device_telemetry_queue": (
            {
                "depth": latest_rt.tel_q_depth,
                "hwm": latest_rt.tel_q_hwm,
                "p_coal": latest_rt.tel_p_coal,
                "p_drop": latest_rt.tel_p_drop,
                "c_drop": latest_rt.tel_c_drop,
                "stack_hwm": latest_rt.tel_stack_hwm,
            }
            if latest_rt is not None
            else None
        ),
    }
