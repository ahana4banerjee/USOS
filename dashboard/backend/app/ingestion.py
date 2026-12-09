import json
from datetime import datetime, timezone
from typing import Any
from pydantic import ValidationError
from sqlalchemy.exc import IntegrityError
from sqlalchemy.orm import Session

from .models import (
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
from .schemas import (
    EventsBatchPayload,
    HealthPayload,
    RegisterPayload,
    RuntimePayload,
    SensorsBatchPayload,
    StatusPayload,
)
from .websocket_manager import ConnectionManager


def _ensure_device(db: Session, device_id: str, now: datetime) -> Device:
    dev = db.query(Device).filter(Device.device_id == device_id).one_or_none()
    if dev is None:
        dev = Device(device_id=device_id, online=True, last_seen_at=now)
        db.add(dev)
        db.flush()
    else:
        dev.last_seen_at = now
    return dev


def _get_or_create_stat(db: Session, device_id: str, channel: str) -> TelemetryIngestionStat:
    stat = (
        db.query(TelemetryIngestionStat)
        .filter(TelemetryIngestionStat.device_id == device_id, TelemetryIngestionStat.channel == channel)
        .one_or_none()
    )
    if stat is None:
        stat = TelemetryIngestionStat(device_id=device_id, channel=channel)
        db.add(stat)
        db.flush()
    return stat


def ingest_mqtt_message(
    db: Session,
    topic: str,
    raw_payload: bytes | str,
    manager: ConnectionManager | None = None,
) -> dict[str, Any]:
    parts = topic.strip("/").split("/")
    if len(parts) != 3 or parts[0] != "usos":
        return {"ok": False, "error": "unsupported_topic", "topic": topic}

    topic_device_id = parts[1]
    channel = parts[2]
    now = datetime.now(timezone.utc)
    stat = _get_or_create_stat(db, topic_device_id, channel)
    stat.messages_received += 1

    try:
        text = raw_payload.decode("utf-8") if isinstance(raw_payload, bytes) else raw_payload
        data = json.loads(text)
        if not isinstance(data, dict):
            raise ValueError("Payload must be a JSON object")
    except Exception as exc:
        stat.messages_rejected += 1
        stat.last_error = f"json_error: {exc}"[:250]
        db.commit()
        return {"ok": False, "error": "invalid_json"}

    payload_dev = data.get("device_id")
    if payload_dev and payload_dev != topic_device_id:
        stat.messages_rejected += 1
        stat.last_error = "device_id mismatch between topic and payload"
        db.commit()
        return {"ok": False, "error": "device_id_mismatch"}

    ws_messages: list[dict[str, Any]] = []

    try:
        if channel == "status":
            msg = StatusPayload.model_validate(data)
            dev = _ensure_device(db, msg.device_id, now)
            dev.online = msg.status == "online"
            ws_messages.append({
                "type": "device_status",
                "device_id": msg.device_id,
                "online": dev.online,
                "ts_ms": msg.ts_ms,
                "received_at": now.isoformat(),
            })

        elif channel == "register":
            msg = RegisterPayload.model_validate(data)
            dev = _ensure_device(db, msg.device_id, now)
            dev.board = msg.board
            dev.fw_version = msg.fw_version
            dev.online = True
            dev.uptime_ms = msg.uptime_ms
            for s in msg.sensors:
                existing = (
                    db.query(SensorMetadata)
                    .filter(SensorMetadata.device_id == msg.device_id, SensorMetadata.sensor_id == s.id)
                    .one_or_none()
                )
                if existing is None:
                    existing = SensorMetadata(
                        device_id=msg.device_id,
                        sensor_idx=s.idx,
                        sensor_id=s.id,
                        sensor_type=s.type,
                        bus=s.bus,
                        pin_or_addr=s.pin_or_addr,
                        min_ms=s.min_ms,
                        max_ms=s.max_ms,
                        req_ms=s.req_ms,
                        adaptive_allowed=s.adaptive,
                        cache_enabled=s.cache,
                    )
                    db.add(existing)
                else:
                    existing.sensor_idx = s.idx
                    existing.sensor_type = s.type
                    existing.bus = s.bus
                    existing.pin_or_addr = s.pin_or_addr
                    existing.min_ms = s.min_ms
                    existing.max_ms = s.max_ms
                    existing.req_ms = s.req_ms
                    existing.adaptive_allowed = s.adaptive
                    existing.cache_enabled = s.cache
            ws_messages.append({
                "type": "device_registered",
                "device_id": msg.device_id,
                "board": msg.board,
                "fw_version": msg.fw_version,
                "sensors": [s.model_dump() for s in msg.sensors],
                "received_at": now.isoformat(),
            })

        elif channel == "sensors":
            msg = SensorsBatchPayload.model_validate(data)
            dev = _ensure_device(db, msg.device_id, now)
            dev.online = True
            dev.uptime_ms = max(dev.uptime_ms, msg.ts_ms)
            inserted = []
            for item in msg.items:
                try:
                    with db.begin_nested():
                        row = SensorTelemetry(
                            device_id=msg.device_id,
                            sensor_id=item.id,
                            sensor_idx=item.idx,
                            seq=msg.seq,
                            device_ts_ms=msg.ts_ms,
                            received_at=now,
                            value=item.val,
                            status_code=item.rc,
                            comm_ok=item.comm_ok,
                            latency_us=item.lat_us,
                            interval_ms=item.interval_ms,
                            health_score=item.score,
                            health_state=item.state,
                            success_reads=item.ok_cnt,
                            error_reads=item.err_cnt,
                            timeout_count=item.to_cnt,
                            cache_hits=item.cache_hits,
                            cache_misses=item.cache_misses,
                        )
                        db.add(row)
                        db.flush()
                        inserted.append(item.model_dump())
                except IntegrityError:
                    stat.duplicates_skipped += 1
            if inserted:
                ws_messages.append({
                    "type": "sensors_batch",
                    "device_id": msg.device_id,
                    "seq": msg.seq,
                    "ts_ms": msg.ts_ms,
                    "received_at": now.isoformat(),
                    "items": inserted,
                })

        elif channel == "health":
            msg = HealthPayload.model_validate(data)
            dev = _ensure_device(db, msg.device_id, now)
            dev.online = True
            dev.uptime_ms = max(dev.uptime_ms, msg.ts_ms)
            dev.latest_health_score = msg.score
            dev.latest_health_state = msg.state
            dev.active_faults_count = sum(c.faults for c in msg.components)
            try:
                with db.begin_nested():
                    snap = SystemHealthSnapshot(
                        device_id=msg.device_id,
                        seq=msg.seq,
                        device_ts_ms=msg.ts_ms,
                        received_at=now,
                        score=msg.score,
                        state=msg.state,
                        degraded_count=msg.degraded,
                        faulted_count=msg.faulted,
                        factor_comm=msg.factors.comm,
                        factor_validity=msg.factors.validity,
                        factor_latency=msg.factors.latency,
                        factor_freshness=msg.factors.freshness,
                        factor_runtime=msg.factors.runtime,
                        factor_memory=msg.factors.memory,
                        components_json=[c.model_dump() for c in msg.components],
                    )
                    db.add(snap)
                    db.flush()
                    ws_messages.append({
                        "type": "health_update",
                        "device_id": msg.device_id,
                        "seq": msg.seq,
                        "ts_ms": msg.ts_ms,
                        "received_at": now.isoformat(),
                        "score": msg.score,
                        "state": msg.state,
                        "degraded": msg.degraded,
                        "faulted": msg.faulted,
                        "factors": msg.factors.model_dump(),
                        "components": [c.model_dump() for c in msg.components],
                    })
            except IntegrityError:
                stat.duplicates_skipped += 1

        elif channel == "runtime":
            msg = RuntimePayload.model_validate(data)
            dev = _ensure_device(db, msg.device_id, now)
            dev.online = True
            dev.uptime_ms = max(dev.uptime_ms, msg.uptime_ms)
            try:
                with db.begin_nested():
                    rm = RuntimeMetric(
                        device_id=msg.device_id,
                        seq=msg.seq,
                        device_ts_ms=msg.ts_ms,
                        received_at=now,
                        uptime_ms=msg.uptime_ms,
                        task_count=msg.task_count,
                        cpu_pct=msg.cpu_pct,
                        free_heap=msg.free_heap,
                        min_heap=msg.min_heap,
                        usos_ram=msg.usos_ram,
                        obs_q_depth=msg.obs_q.depth,
                        obs_q_peak=msg.obs_q.peak,
                        obs_q_drops=msg.obs_q.drops,
                        tel_q_depth=msg.tel_q.depth,
                        tel_q_hwm=msg.tel_q.hwm,
                        tel_p_coal=msg.tel_q.p_coal,
                        tel_p_drop=msg.tel_q.p_drop,
                        tel_c_drop=msg.tel_q.c_drop,
                        tel_stack_hwm=msg.tel_q.stack_hwm,
                        tasks_json=[t.model_dump() for t in msg.tasks],
                    )
                    db.add(rm)
                    db.flush()
                    ws_messages.append({
                        "type": "runtime_update",
                        "device_id": msg.device_id,
                        "seq": msg.seq,
                        "ts_ms": msg.ts_ms,
                        "received_at": now.isoformat(),
                        "uptime_ms": msg.uptime_ms,
                        "task_count": msg.task_count,
                        "cpu_pct": msg.cpu_pct,
                        "free_heap": msg.free_heap,
                        "min_heap": msg.min_heap,
                        "usos_ram": msg.usos_ram,
                        "obs_q": msg.obs_q.model_dump(),
                        "tel_q": msg.tel_q.model_dump(),
                        "tasks": [t.model_dump() for t in msg.tasks],
                    })
            except IntegrityError:
                stat.duplicates_skipped += 1

        elif channel == "events":
            msg = EventsBatchPayload.model_validate(data)
            dev = _ensure_device(db, msg.device_id, now)
            dev.online = True
            dev.uptime_ms = max(dev.uptime_ms, msg.ts_ms)
            for ev in msg.events:
                kind = ev.get("kind")
                ev_seq = int(ev.get("seq", msg.seq))
                ev_ts = int(ev.get("ts_ms", msg.ts_ms))
                try:
                    with db.begin_nested():
                        if kind == "FAULT":
                            fe = FaultEvent(
                                device_id=msg.device_id,
                                seq=ev_seq,
                                device_ts_ms=ev_ts,
                                received_at=now,
                                component=str(ev["comp"]),
                                component_id=int(ev["comp_id"]),
                                fault_type=str(ev["fault"]),
                                severity=str(ev["sev"]),
                                status_code=int(ev.get("rc", 0)),
                                context_value=int(ev.get("ctx", 0)),
                            )
                            db.add(fe)
                            db.flush()
                            dev.active_faults_count += 1
                            ws_messages.append({"type": "fault_event", "device_id": msg.device_id, "received_at": now.isoformat(), **ev})
                        elif kind == "RECOVERY":
                            re = RecoveryEvent(
                                device_id=msg.device_id,
                                seq=ev_seq,
                                device_ts_ms=ev_ts,
                                received_at=now,
                                component=str(ev["comp"]),
                                component_id=int(ev["comp_id"]),
                                state=str(ev["state"]),
                                tier=str(ev["tier"]),
                                fault_type=str(ev.get("fault", "NONE")),
                                attempt=int(ev.get("attempt", 0)),
                                result=str(ev["result"]),
                                isolated=bool(ev.get("isolated", False)),
                            )
                            db.add(re)
                            db.flush()
                            ws_messages.append({"type": "recovery_event", "device_id": msg.device_id, "received_at": now.isoformat(), **ev})
                        elif kind == "ADAPTIVE":
                            ae = AdaptiveEvent(
                                device_id=msg.device_id,
                                seq=ev_seq,
                                device_ts_ms=ev_ts,
                                received_at=now,
                                component=str(ev["comp"]),
                                component_id=int(ev["comp_id"]),
                                old_ms=int(ev["old_ms"]),
                                new_ms=int(ev["new_ms"]),
                                old_mode=str(ev["old_mode"]),
                                new_mode=str(ev["new_mode"]),
                                reason=str(ev["reason"]),
                            )
                            db.add(ae)
                            db.flush()
                            ws_messages.append({"type": "adaptive_event", "device_id": msg.device_id, "received_at": now.isoformat(), **ev})
                        elif kind == "HEALTH_TRANSITION":
                            dev.latest_health_state = str(ev["new_state"])
                            dev.latest_health_score = int(ev["score"])
                            ws_messages.append({"type": "health_transition", "device_id": msg.device_id, "received_at": now.isoformat(), **ev})
                        else:
                            raise ValueError(f"Unsupported event kind: {kind}")
                except IntegrityError:
                    stat.duplicates_skipped += 1
        else:
            stat.messages_rejected += 1
            stat.last_error = f"unsupported_channel: {channel}"
            db.commit()
            return {"ok": False, "error": "unsupported_channel"}

        stat.messages_valid += 1
        db.commit()
    except (ValidationError, KeyError, TypeError, ValueError) as exc:
        db.rollback()
        stat = _get_or_create_stat(db, topic_device_id, channel)
        stat.messages_rejected += 1
        stat.last_error = str(exc)[:250]
        db.commit()
        return {"ok": False, "error": "validation_error", "detail": str(exc)}

    if manager is not None:
        for wm in ws_messages:
            manager.broadcast_from_thread(wm)

    return {"ok": True, "channel": channel, "device_id": topic_device_id}
