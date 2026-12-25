#include "usos_telemetry_internal.h"
#include "usos_pal_telemetry.h"

void usos_mqtt_client_start(void)
{
    usos_pal_tel_transport_start();
}

bool usos_mqtt_client_is_connected(void)
{
    return usos_pal_tel_transport_is_connected();
}

int usos_mqtt_client_publish(const char *topic, const char *payload, size_t len,
                             int qos, bool retain, void *ctx)
{
    return usos_pal_tel_transport_publish(topic, payload, len, qos, retain, ctx);
}

uint32_t usos_mqtt_client_reconnect_count(void)
{
    return usos_pal_tel_transport_reconnect_count();
}

uint32_t usos_mqtt_client_static_ram(void)
{
    return usos_pal_tel_static_ram_bytes();
}
