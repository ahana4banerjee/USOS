#include "usos_pal_telemetry.h"
#include "usos_pal_rtos.h"
#include "usos_registry.h"
#include "usos_telemetry_internal.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "mqtt_client.h"
#include "nvs_flash.h"

#include <stdio.h>
#include <string.h>

#if USOS_ENABLE_TELEMETRY

#ifndef CONFIG_USOS_WIFI_SSID
#define CONFIG_USOS_WIFI_SSID "Wokwi-GUEST"
#endif

#ifndef CONFIG_USOS_WIFI_PASSWORD
#define CONFIG_USOS_WIFI_PASSWORD ""
#endif

#ifndef CONFIG_USOS_MQTT_BROKER_URI
#define CONFIG_USOS_MQTT_BROKER_URI "mqtt://broker.hivemq.com:1883"
#endif

#ifndef CONFIG_USOS_MQTT_USERNAME
#define CONFIG_USOS_MQTT_USERNAME ""
#endif

#ifndef CONFIG_USOS_MQTT_PASSWORD
#define CONFIG_USOS_MQTT_PASSWORD ""
#endif

static StackType_t s_tel_stack[USOS_TEL_TASK_STACK_SIZE / sizeof(StackType_t)];
static StaticTask_t s_tel_tcb;
static TaskHandle_t s_tel_task_handle = NULL;
static volatile uint32_t s_tel_stack_hwm = 0U;

static esp_mqtt_client_handle_t s_mqtt_client = NULL;
static volatile bool s_mqtt_connected = false;
static volatile bool s_wifi_connected = false;
static uint32_t s_reconnect_count = 0U;
static uint32_t s_connect_count = 0U;
static uint32_t s_wifi_retry_ms = 1000U;
static bool s_started = false;

static char s_topic_lwt[64];
static char s_lwt_payload[128];
static char s_reg_buf[USOS_TEL_JSON_BUF_SIZE];

static void start_mqtt_if_ready(void);

static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_data;

    if (base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        (void)esp_wifi_connect();
    } else if (base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        s_wifi_connected = false;
        s_mqtt_connected = false;
        if (s_wifi_retry_ms < 30000U) {
            s_wifi_retry_ms *= 2U;
        }
        (void)esp_wifi_connect();
    } else if (base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        s_wifi_connected = true;
        s_wifi_retry_ms = 1000U;
        start_mqtt_if_ready();
    }
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)handler_args;
    (void)base;
    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED: {
            s_mqtt_connected = true;
            if (s_connect_count > 0U) {
                s_reconnect_count++;
            }
            s_connect_count++;

            char topic[64];
            uint32_t now_ms = usos_pal_tick_ms();
            size_t slen = usos_tel_serialize_status(s_reg_buf, sizeof(s_reg_buf), true, now_ms);
            if (slen > 0U) {
                snprintf(topic, sizeof(topic), "usos/%s/status", usos_registry_device_id());
                (void)esp_mqtt_client_publish(ev->client, topic, s_reg_buf, (int)slen, 1, 1);
            }
            size_t rlen = usos_tel_serialize_register(s_reg_buf, sizeof(s_reg_buf), now_ms);
            if (rlen > 0U) {
                snprintf(topic, sizeof(topic), "usos/%s/register", usos_registry_device_id());
                (void)esp_mqtt_client_publish(ev->client, topic, s_reg_buf, (int)rlen, 1, 1);
            }
            usos_pal_log("USOS_TEL", "MQTT connected (broker=%s)", CONFIG_USOS_MQTT_BROKER_URI);
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
            s_mqtt_connected = false;
            usos_pal_log("USOS_TEL", "MQTT disconnected (local USOS continues)");
            break;
        case MQTT_EVENT_ERROR:
            s_mqtt_connected = false;
            break;
        default:
            break;
    }
}

static void start_mqtt_if_ready(void)
{
    if (s_mqtt_client != NULL || strlen(CONFIG_USOS_MQTT_BROKER_URI) == 0U) {
        return;
    }

    snprintf(s_topic_lwt, sizeof(s_topic_lwt), "usos/%s/status", usos_registry_device_id());
    size_t lwt_len = usos_tel_serialize_status(s_lwt_payload, sizeof(s_lwt_payload), false, 0U);

    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = CONFIG_USOS_MQTT_BROKER_URI,
        .session.keepalive = 30,
        .network.reconnect_timeout_ms = 5000,
        .network.disable_auto_reconnect = false,
        .session.last_will.topic = s_topic_lwt,
        .session.last_will.msg = s_lwt_payload,
        .session.last_will.msg_len = (int)lwt_len,
        .session.last_will.qos = 1,
        .session.last_will.retain = 1,
    };

    if (strlen(CONFIG_USOS_MQTT_USERNAME) > 0U) {
        cfg.credentials.username = CONFIG_USOS_MQTT_USERNAME;
    }
    if (strlen(CONFIG_USOS_MQTT_PASSWORD) > 0U) {
        cfg.credentials.authentication.password = CONFIG_USOS_MQTT_PASSWORD;
    }

    s_mqtt_client = esp_mqtt_client_init(&cfg);
    if (s_mqtt_client == NULL) {
        usos_pal_log("USOS_TEL", "WARN: esp_mqtt_client_init failed");
        return;
    }
    (void)esp_mqtt_client_register_event(s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    (void)esp_mqtt_client_start(s_mqtt_client);
}

int usos_pal_tel_task_start(usos_task_fn_t fn, void *arg, uint32_t stack_bytes, uint32_t prio)
{
    (void)stack_bytes;
    if (fn == NULL) {
        return -1;
    }
    if (s_tel_task_handle == NULL) {
        s_tel_task_handle = xTaskCreateStatic(
            fn,
            "usos_tel_task",
            (uint32_t)(USOS_TEL_TASK_STACK_SIZE / sizeof(StackType_t)),
            arg,
            prio,
            s_tel_stack,
            &s_tel_tcb);
    }
    return (s_tel_task_handle != NULL) ? 0 : -1;
}

uint32_t usos_pal_tel_get_stack_hwm(void)
{
    if (s_tel_task_handle != NULL) {
        s_tel_stack_hwm = (uint32_t)(uxTaskGetStackHighWaterMark(s_tel_task_handle) * sizeof(StackType_t));
    }
    return s_tel_stack_hwm;
}

uint32_t usos_pal_tel_static_ram_bytes(void)
{
    return (uint32_t)(sizeof(s_tel_stack) + sizeof(s_tel_tcb) + sizeof(s_tel_task_handle) +
                      sizeof(s_topic_lwt) + sizeof(s_lwt_payload) + sizeof(s_reg_buf) +
                      sizeof(s_mqtt_client) + sizeof(s_mqtt_connected) +
                      sizeof(s_wifi_connected) + sizeof(s_reconnect_count) +
                      sizeof(s_connect_count) + sizeof(s_wifi_retry_ms) + sizeof(s_started));
}

void usos_pal_tel_transport_start(void)
{
    if (s_started) {
        return;
    }
    s_started = true;

    if (strlen(CONFIG_USOS_WIFI_SSID) == 0U) {
        usos_pal_log("USOS_TEL", "Wi-Fi SSID empty; telemetry running in offline queue mode");
        return;
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        (void)nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return;
    }

    err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return;
    }

    (void)esp_netif_create_default_wifi_sta();

    wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&wcfg) != ESP_OK) {
        return;
    }

    (void)esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL);
    (void)esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL);

    wifi_config_t sta_cfg = {0};
    strncpy((char *)sta_cfg.sta.ssid, CONFIG_USOS_WIFI_SSID, sizeof(sta_cfg.sta.ssid) - 1U);
    strncpy((char *)sta_cfg.sta.password, CONFIG_USOS_WIFI_PASSWORD, sizeof(sta_cfg.sta.password) - 1U);

    (void)esp_wifi_set_mode(WIFI_MODE_STA);
    (void)esp_wifi_set_config(WIFI_IF_STA, &sta_cfg);
    (void)esp_wifi_start();
}

bool usos_pal_tel_transport_is_connected(void)
{
    return s_mqtt_connected;
}

int usos_pal_tel_transport_publish(const char *topic, const char *payload, size_t len,
                                   int qos, bool retain, void *ctx)
{
    (void)ctx;
    if (!s_mqtt_connected || s_mqtt_client == NULL || topic == NULL || payload == NULL) {
        return -1;
    }
    int msg_id = esp_mqtt_client_enqueue(s_mqtt_client, topic, payload, (int)len,
                                         qos, retain ? 1 : 0, true);
    return (msg_id >= 0) ? 0 : -1;
}

uint32_t usos_pal_tel_transport_reconnect_count(void)
{
    return s_reconnect_count;
}

#else

int usos_pal_tel_task_start(usos_task_fn_t fn, void *arg, uint32_t stack_bytes, uint32_t prio)
{
    (void)fn; (void)arg; (void)stack_bytes; (void)prio;
    return -1;
}
uint32_t usos_pal_tel_get_stack_hwm(void) { return 0U; }
uint32_t usos_pal_tel_static_ram_bytes(void) { return 0U; }
void usos_pal_tel_transport_start(void) {}
bool usos_pal_tel_transport_is_connected(void) { return false; }
int usos_pal_tel_transport_publish(const char *topic, const char *payload, size_t len,
                                   int qos, bool retain, void *ctx)
{
    (void)topic; (void)payload; (void)len; (void)qos; (void)retain; (void)ctx;
    return -1;
}
uint32_t usos_pal_tel_transport_reconnect_count(void) { return 0U; }

#endif
