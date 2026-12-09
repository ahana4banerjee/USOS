import os
import subprocess
from pathlib import Path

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
from app.websocket_manager import ws_manager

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


def test_c_firmware_to_backend_websocket_e2e():
    settings.mqtt_enabled = False
    Base.metadata.drop_all(bind=TEST_ENGINE)
    Base.metadata.create_all(bind=TEST_ENGINE)
    app.dependency_overrides[get_db] = override_get_db

    repo_root = Path(__file__).resolve().parents[3]
    emitter = repo_root / "tests" / "unit" / "build" / "emit_e2e_telemetry.exe"
    assert emitter.exists(), f"Missing {emitter}; build tests/unit first"

    proc = subprocess.run([str(emitter)], capture_output=True, text=True, check=True)
    lines = [ln for ln in proc.stdout.strip().splitlines() if "\t" in ln]
    assert len(lines) >= 6

    with TestClient(app) as client:
        with client.websocket_connect("/ws/live") as ws:
            hello = ws.receive_json()
            assert hello["type"] == "ws_connected"

            db = TestingSessionLocal()
            try:
                for ln in lines:
                    topic, payload = ln.split("\t", 1)
                    res = ingest_mqtt_message(db, topic, payload, manager=ws_manager)
                    assert res["ok"] is True, f"Failed on {topic}: {res} | {payload}"
            finally:
                db.close()

            ws_types = set()
            for _ in range(4):
                msg = ws.receive_json()
                ws_types.add(msg["type"])
            assert "device_status" in ws_types

        dev = client.get("/api/devices/esp32-e2e-01")
        assert dev.status_code == 200
        assert dev.json()["device"]["online"] is True

        faults = client.get("/api/devices/esp32-e2e-01/faults").json()
        recoveries = client.get("/api/devices/esp32-e2e-01/recovery").json()
        sensors = client.get("/api/devices/esp32-e2e-01/sensors").json()
        assert len(faults) >= 1
        assert len(recoveries) >= 1
        assert "dht_main" in sensors["latest"]
        assert "bmp_env" in sensors["latest"]

    app.dependency_overrides.clear()
