import asyncio
from contextlib import asynccontextmanager
from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware

from .config import settings
from .database import Base, engine
from .mqtt_subscriber import mqtt_subscriber
from .routers.api import router as api_router
from .websocket_manager import ws_manager


@asynccontextmanager
async def lifespan(app: FastAPI):
    ws_manager.set_loop(asyncio.get_running_loop())
    try:
        Base.metadata.create_all(bind=engine)
    except Exception:
        pass
    mqtt_subscriber.start()
    try:
        yield
    finally:
        mqtt_subscriber.stop()


app = FastAPI(
    title="USOS Telemetry & Reliability Backend",
    version="0.7.0",
    lifespan=lifespan,
)

origins = [o.strip() for o in settings.cors_origins.split(",") if o.strip()]
app.add_middleware(
    CORSMiddleware,
    allow_origins=origins or ["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

app.include_router(api_router)


@app.websocket("/ws/live")
async def websocket_live(ws: WebSocket):
    await ws_manager.connect(ws)
    try:
        await ws.send_json({"type": "ws_connected", "mqtt_connected": mqtt_subscriber.connected})
        while True:
            text = await ws.receive_text()
            if text == "ping":
                await ws.send_json({"type": "pong", "mqtt_connected": mqtt_subscriber.connected})
    except WebSocketDisconnect:
        ws_manager.disconnect(ws)
    except Exception:
        ws_manager.disconnect(ws)
