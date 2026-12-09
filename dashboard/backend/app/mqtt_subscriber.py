import logging
from typing import Any
import paho.mqtt.client as mqtt

from .config import settings
from .database import SessionLocal
from .ingestion import ingest_mqtt_message
from .websocket_manager import ws_manager

logger = logging.getLogger("usos.mqtt")


class USOSMqttSubscriber:
    def __init__(self) -> None:
        self.connected: bool = False
        self._client: mqtt.Client | None = None

    def _on_connect(
        self,
        client: mqtt.Client,
        userdata: Any,
        flags: Any,
        reason_code: Any,
        properties: Any = None,
    ) -> None:
        self.connected = True
        client.subscribe(settings.mqtt_topic_prefix, qos=1)
        logger.info("Subscribed to %s on %s:%s", settings.mqtt_topic_prefix, settings.mqtt_broker_host, settings.mqtt_broker_port)

    def _on_disconnect(
        self,
        client: mqtt.Client,
        userdata: Any,
        disconnect_flags: Any,
        reason_code: Any,
        properties: Any = None,
    ) -> None:
        self.connected = False
        logger.warning("MQTT subscriber disconnected (rc=%s)", reason_code)

    def _on_message(self, client: mqtt.Client, userdata: Any, msg: mqtt.MQTTMessage) -> None:
        db = SessionLocal()
        try:
            ingest_mqtt_message(db, msg.topic, msg.payload, manager=ws_manager)
        except Exception as exc:
            logger.exception("Error ingesting MQTT message on %s: %s", msg.topic, exc)
        finally:
            db.close()

    def start(self) -> None:
        if not settings.mqtt_enabled or self._client is not None:
            return
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="usos-backend-subscriber")
        if settings.mqtt_username:
            client.username_pw_set(settings.mqtt_username, settings.mqtt_password)
        client.on_connect = self._on_connect
        client.on_disconnect = self._on_disconnect
        client.on_message = self._on_message
        client.reconnect_delay_set(min_delay=1, max_delay=30)
        try:
            client.connect_async(settings.mqtt_broker_host, settings.mqtt_broker_port, keepalive=30)
            client.loop_start()
            self._client = client
        except Exception as exc:
            logger.warning("Failed to start MQTT subscriber (%s); REST API continues", exc)

    def stop(self) -> None:
        if self._client is not None:
            self._client.loop_stop()
            self._client.disconnect()
            self._client = None
            self.connected = False


mqtt_subscriber = USOSMqttSubscriber()
