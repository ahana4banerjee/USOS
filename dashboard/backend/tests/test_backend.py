import json
import os
from datetime import datetime, timedelta, timezone

os.environ["DATABASE_URL"] = "sqlite:///:memory:"
os.environ["MQTT_ENABLED"] = "false"

from fastapi.testclient import TestClient
from sqlalchemy import create_engine
from sqlalchemy.orm import sessionmaker
from sqlalchemy.pool import StaticPool

from app.config import settings
from app.database import Base, get_db
from app.ingestion import ingest_mqtt_message
from app.main import app
from app.models import (
    AdaptiveEvent,
    Device,
    FaultEvent,
    RecoveryEvent,
    RuntimeMetric,
    SensorTelemetry,
    SystemHealthSnapshot,
    TelemetryIngestionStat,
)
from app.websocket_manager import ws_manager

# Use in-memory SQLite with StaticPool for fast, isolated backend unit/integration tests
TEST_ENGINE = create_engine(
    "sqlite:///:memory:",
    connect_args={"check_same_thread": False},
    poolclass=StaticPool,
)
TestingSessionLocal = sessionmaker(bind=TEST_ENGINE, autoflush=False, autocommit=False)


def override_get_db():
    db = TestingSessionLocal()
    try:
        yield db
    finally:
        db.close()


def setup_module():
    settings.mqtt_enabled = False
    Base.metadata.create_all(bind=TEST_ENGINE)
    app.dependency_overrides[get_db] = override_get_db


def teardown_module():
    app.dependency_overrides.clear()
    Base.metadata.drop_all(bind=TEST_ENGINE)


def _reset_db():
    Base.metadata.drop_all(bind=TEST_ENGINE)
    Base.metadata.create_all(bind=TEST_ENGINE)


def test_mqtt_ingestion_persistence_and_deduplication():
    _reset_db()
    db = TestingSessionLocal()
    try:
        # 1. Register + status
        res = ingest_mqtt_message(
            db,
            "usos/esp32-test-01/register",
            json.dumps({
                "schema": 1,
                "device_id": "esp32-test-01",
                "board": "ESP32",
                "fw_version": "0.7.0",
                "ts_ms": 500,
                "uptime_ms": 500,
                "sensors": [
                    {
                        "idx": 0, "id": "dht_main", "type": "DHT22", "bus": "GPIO",
                        "pin_or_addr": 4, "min_ms": 2000, "max_ms": 10000,
                        "req_ms": 0, "adaptive": True, "cache": False,
                    }
                ],
            }),
        )
        assert res["ok"] is True

        # 2. Sensors batch + duplicate delivery
        sensors_payload = json.dumps({
            "schema": 1,
            "device_id": "esp32-test-01",
            "seq": 10,
            "ts_ms": 2000,
            "prio": "PERIODIC",
            "type": "sensors_batch",
            "items": [
                {
                    "id": "dht_main", "idx": 0, "val": 24.5, "rc": 0, "comm_ok": True,
                    "lat_us": 4100, "interval_ms": 2000, "score": 100, "state": "HEALTHY",
                    "ok_cnt": 1, "err_cnt": 0, "to_cnt": 0, "cache_hits": 0, "cache_misses": 1,
                }
            ],
        })
        assert ingest_mqtt_message(db, "usos/esp32-test-01/sensors", sensors_payload)["ok"] is True
        assert ingest_mqtt_message(db, "usos/esp32-test-01/sensors", sensors_payload)["ok"] is True
        assert db.query(SensorTelemetry).count() == 1
        stat = db.query(TelemetryIngestionStat).filter_by(device_id="esp32-test-01", channel="sensors").one()
        assert stat.duplicates_skipped == 1

        # 3. Health + Runtime
        assert ingest_mqtt_message(
            db,
            "usos/esp32-test-01/health",
            json.dumps({
                "schema": 1, "device_id": "esp32-test-01", "seq": 11, "ts_ms": 2000,
                "prio": "PERIODIC", "type": "health", "score": 95, "state": "HEALTHY",
                "degraded": 0, "faulted": 0,
                "factors": {"comm": 100, "validity": 100, "latency": 90, "freshness": 100, "runtime": 95, "memory": 95},
                "components": [{"id": "dht_main", "idx": 0, "score": 100, "state": "HEALTHY", "faults": 0}],
            }),
        )["ok"] is True

        assert ingest_mqtt_message(
            db,
            "usos/esp32-test-01/runtime",
            json.dumps({
                "schema": 1, "device_id": "esp32-test-01", "seq": 12, "ts_ms": 2000,
                "prio": "PERIODIC", "type": "runtime", "uptime_ms": 2000, "task_count": 7,
                "cpu_pct": 1.6, "free_heap": 250000, "min_heap": 245000, "usos_ram": 12400,
                "obs_q": {"depth": 0, "peak": 2, "drops": 0},
                "tel_q": {"depth": 1, "hwm": 3, "p_coal": 0, "p_drop": 0, "c_drop": 0, "stack_hwm": 1800},
                "tasks": [{"name": "usos_task", "state": 2, "cpu_pct": 0.4, "hwm": 1668}],
            }),
        )["ok"] is True

        # 4. Events batch (FAULT + RECOVERY + ADAPTIVE)
        assert ingest_mqtt_message(
            db,
            "usos/esp32-test-01/events",
            json.dumps({
                "schema": 1, "device_id": "esp32-test-01", "seq": 13, "ts_ms": 2500,
                "prio": "CRITICAL", "type": "events_batch",
                "events": [
                    {"kind": "FAULT", "seq": 13, "ts_ms": 2400, "comp": "dht_main", "comp_id": 0,
                     "fault": "TIMEOUT", "sev": "ERROR", "rc": -2, "ctx": 1},
                    {"kind": "RECOVERY", "seq": 14, "ts_ms": 2450, "comp": "dht_main", "comp_id": 0,
                     "state": "EXECUTING", "tier": "RETRY", "fault": "TIMEOUT", "attempt": 1,
                     "result": "SUCCESS", "isolated": False},
                    {"kind": "ADAPTIVE", "seq": 15, "ts_ms": 2490, "comp": "dht_main", "comp_id": 0,
                     "old_ms": 4000, "new_ms": 2000, "old_mode": "STABLE", "new_mode": "HIGH_ACTIVITY",
                     "reason": "RAPID_CHANGE"},
                ],
            }),
        )["ok"] is True

        assert db.query(SystemHealthSnapshot).count() == 1
        assert db.query(RuntimeMetric).count() == 1
        assert db.query(FaultEvent).count() == 1
        assert db.query(RecoveryEvent).count() == 1
        assert db.query(AdaptiveEvent).count() == 1
    finally:
        db.close()


def test_invalid_payload_rejection():
    _reset_db()
    db = TestingSessionLocal()
    try:
        r1 = ingest_mqtt_message(db, "usos/esp32-bad/sensors", "{not valid json")
        assert r1["ok"] is False

        r2 = ingest_mqtt_message(db, "usos/esp32-bad/sensors", json.dumps({"device_id": "other", "seq": 1}))
        assert r2["ok"] is False

        r3 = ingest_mqtt_message(db, "usos/esp32-bad/sensors", json.dumps({"device_id": "esp32-bad", "seq": 1, "items": []}))
        assert r3["ok"] is False

        r4 = ingest_mqtt_message(db, "invalid/topic", "{}")
        assert r4["ok"] is False

        stat = db.query(TelemetryIngestionStat).filter_by(device_id="esp32-bad", channel="sensors").one()
        assert stat.messages_rejected == 3
    finally:
        db.close()


def test_rest_endpoints_pagination_and_time_filters():
    test_mqtt_ingestion_persistence_and_deduplication()
    with TestClient(app) as client:
        assert client.get("/api/health").status_code == 200
        ov = client.get("/api/system/overview")
        assert ov.status_code == 200
        assert ov.json()["total_devices"] == 1
        assert ov.json()["total_faults"] == 1

        devs = client.get("/api/devices").json()
        assert len(devs) == 1 and devs[0]["device_id"] == "esp32-test-01"

        assert client.get("/api/devices/missing-dev").status_code == 404
        assert client.get("/api/devices/esp32-test-01").status_code == 200
        assert len(client.get("/api/devices/esp32-test-01/health").json()) == 1

        sensors_resp = client.get("/api/devices/esp32-test-01/sensors?sensor_id=dht_main&limit=10").json()
        assert len(sensors_resp["history"]) == 1
        assert sensors_resp["latest"]["dht_main"]["value"] == 24.5

        assert len(client.get("/api/devices/esp32-test-01/runtime").json()) == 1
        assert len(client.get("/api/devices/esp32-test-01/faults").json()) == 1
        assert len(client.get("/api/devices/esp32-test-01/recovery").json()) == 1
        assert len(client.get("/api/devices/esp32-test-01/adaptive").json()) == 1
        assert client.get("/api/devices/esp32-test-01/telemetry").status_code == 200

        # Future start_ts should return empty history
        future = (datetime.now(timezone.utc) + timedelta(hours=1)).isoformat()
        empty = client.get("/api/devices/esp32-test-01/faults", params={"start_ts": future}).json()
        assert empty == []


def test_websocket_live_broadcast():
    _reset_db()
    with TestClient(app) as client:
        with client.websocket_connect("/ws/live") as ws:
            hello = ws.receive_json()
            assert hello["type"] == "ws_connected"

            ws.send_text("ping")
            pong = ws.receive_json()
            assert pong["type"] == "pong"

            db = TestingSessionLocal()
            try:
                ingest_mqtt_message(
                    db,
                    "usos/esp32-ws-01/status",
                    json.dumps({"schema": 1, "device_id": "esp32-ws-01", "status": "online", "ts_ms": 100}),
                    manager=ws_manager,
                )
            finally:
                db.close()

            msg = ws.receive_json()
            assert msg["type"] == "device_status"
            assert msg["device_id"] == "esp32-ws-01"
            assert msg["online"] is True
