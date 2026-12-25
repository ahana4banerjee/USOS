#include "usos_registry.h"
#include <stddef.h>
#include <string.h>

static usos_sensor_entry_t s_registry[USOS_MAX_SENSORS];
static uint8_t s_sensor_count = 0;
static const usos_adapter_config_t *s_adapter_cfg = NULL;

static uint32_t resolve_initial_interval(const usos_sensor_config_t *cfg)
{
    if (!cfg->adaptive_allowed && cfg->required_rate_ms > 0U) {
        return cfg->required_rate_ms;
    }
    if (cfg->min_rate_ms > 0U) {
        return cfg->min_rate_ms;
    }
    return (cfg->max_rate_ms > 0U) ? cfg->max_rate_ms : 1000U;
}

int usos_registry_init(const usos_adapter_config_t *config)
{
    if (config == NULL) {
        return -1;
    }

    memset(s_registry, 0, sizeof(s_registry));
    s_sensor_count = 0;
    s_adapter_cfg = config;

    for (uint8_t i = 0; i < USOS_MAX_SENSORS; ++i) {
        const usos_sensor_config_t *cfg = &config->sensors[i];
        if (cfg->id == NULL) {
            continue;
        }
        if (cfg->max_rate_ms > 0U && cfg->min_rate_ms > cfg->max_rate_ms) {
            return -2; /* Invalid interval bounds: min_rate_ms > max_rate_ms */
        }
        if (usos_registry_find_by_id(cfg->id) >= 0) {
            return -3; /* Duplicate sensor instance ID */
        }
        if (cfg->channel_count > USOS_MAX_CHANNELS) {
            return -4; /* Exceeds USOS_MAX_CHANNELS */
        }

        usos_sensor_entry_t *entry = &s_registry[s_sensor_count++];
        entry->config = cfg;
        entry->state = USOS_HEALTH_HEALTHY;
        entry->health_score = 100U;
        entry->current_interval_ms = resolve_initial_interval(cfg);
        entry->has_valid_init_read = false;
        entry->cache_valid = false;
        entry->is_stale = false;
    }

    return 0;
}

uint8_t usos_registry_count(void)
{
    return s_sensor_count;
}

usos_sensor_entry_t *usos_registry_get(uint8_t index)
{
    if (index >= s_sensor_count) {
        return NULL;
    }
    return &s_registry[index];
}

int usos_registry_find_by_id(const char *id)
{
    if (id == NULL) {
        return -1;
    }
    for (uint8_t i = 0; i < s_sensor_count; ++i) {
        if (s_registry[i].config != NULL && s_registry[i].config->id != NULL &&
            strcmp(s_registry[i].config->id, id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int usos_registry_find_by_symbol(const char *symbol)
{
    if (symbol == NULL) {
        return -1;
    }
    for (uint8_t i = 0; i < s_sensor_count; ++i) {
        if (s_registry[i].config != NULL &&
            s_registry[i].config->wrapped_symbol != NULL &&
            strcmp(s_registry[i].config->wrapped_symbol, symbol) == 0) {
            return (int)i;
        }
    }
    return -1;
}

void usos_registry_update_sample(uint8_t index, float value, int32_t status_code,
                                 uint32_t now_ms)
{
    usos_sensor_entry_t *entry = usos_registry_get(index);
    if (entry == NULL) {
        return;
    }

    if (status_code == 0) {
        entry->last_success_ms = now_ms;
        entry->cached_value = value;
        entry->cache_ts_ms = now_ms;
        entry->has_valid_init_read = true;
        entry->cache_valid = true;
        entry->is_stale = false;
    } else {
        entry->fault_count++;
        entry->cache_valid = false;
    }
}

bool usos_registry_should_use_cache(uint8_t index, uint32_t now_ms,
                                    float *out_value, uint32_t *out_orig_ts_ms,
                                    bool *out_is_stale)
{
    usos_sensor_entry_t *entry = usos_registry_get(index);
    if (entry == NULL || entry->config == NULL) {
        return false;
    }

    /* Default is pass-through unless explicitly opted in */
    if (!entry->config->cache_enabled) {
        return false;
    }

    /* Never return cached data after a failed initial read unless permitted */
    if (!entry->has_valid_init_read && !entry->config->allow_stale_on_init_fail) {
        entry->cache_misses++;
        return false;
    }

    if (!entry->cache_valid) {
        entry->cache_misses++;
        return false;
    }

    if ((now_ms - entry->cache_ts_ms) < entry->current_interval_ms) {
        entry->cache_hits++;
        entry->is_stale = true;
        if (out_value != NULL) {
            *out_value = entry->cached_value;
        }
        if (out_orig_ts_ms != NULL) {
            *out_orig_ts_ms = entry->cache_ts_ms;
        }
        if (out_is_stale != NULL) {
            *out_is_stale = true;
        }
        return true;
    }

    entry->cache_misses++;
    return false;
}

void usos_registry_invalidate_cache(uint8_t index)
{
    usos_sensor_entry_t *entry = usos_registry_get(index);
    if (entry == NULL) {
        return;
    }
    entry->cache_valid = false;
    entry->is_stale = true;
}

uint32_t usos_registry_static_ram(void)
{
    return (uint32_t)(sizeof(s_registry) + sizeof(s_sensor_count) + sizeof(s_adapter_cfg));
}

const char *usos_registry_device_id(void)
{
    if (s_adapter_cfg != NULL && s_adapter_cfg->device_id != NULL) {
        return s_adapter_cfg->device_id;
    }
    return "usos-device";
}

usos_board_type_t usos_registry_board(void)
{
    return (s_adapter_cfg != NULL) ? s_adapter_cfg->board : USOS_BOARD_UNKNOWN;
}

const char *usos_registry_board_str(usos_board_type_t board)
{
    switch (board) {
        case USOS_BOARD_ESP32: return "ESP32";
        default:               return "UNKNOWN";
    }
}

const char *usos_registry_sensor_type_str(usos_sensor_type_t type)
{
    switch (type) {
        case USOS_SENSOR_DHT22:   return "DHT22";
        case USOS_SENSOR_BMP280:  return "BMP280";
        case USOS_SENSOR_HCSR04:  return "HCSR04";
        case USOS_SENSOR_LDR:     return "LDR";
        case USOS_SENSOR_MPU6050:        return "MPU6050";
        case USOS_SENSOR_DS18B20:        return "DS18B20";
        case USOS_SENSOR_BMP180:         return "BMP180";
        case USOS_SENSOR_PIR_HCSR501:    return "PIR_HCSR501";
        case USOS_SENSOR_MQ2:            return "MQ2";
        case USOS_SENSOR_HX711:          return "HX711";
        case USOS_SENSOR_MFRC522:        return "MFRC522";
        case USOS_SENSOR_NTC_THERMISTOR: return "NTC_THERMISTOR";
        case USOS_SENSOR_POTENTIOMETER:  return "POTENTIOMETER";
        case USOS_SENSOR_JOYSTICK:       return "JOYSTICK";
        case USOS_SENSOR_PUSHBUTTON:     return "PUSHBUTTON";
        case USOS_SENSOR_CUSTOM:         return "CUSTOM";
        default:                  return "NONE";
    }
}

const char *usos_registry_category_str(usos_sensor_category_t cat)
{
    switch (cat) {
        case USOS_CAT_ENVIRONMENTAL:      return "ENVIRONMENTAL";
        case USOS_CAT_MOTION_INERTIAL:    return "MOTION_INERTIAL";
        case USOS_CAT_DISTANCE_PROXIMITY: return "DISTANCE_PROXIMITY";
        case USOS_CAT_LIGHT_OPTICAL:      return "LIGHT_OPTICAL";
        case USOS_CAT_GAS_AIR_QUALITY:    return "GAS_AIR_QUALITY";
        case USOS_CAT_LOAD_FORCE:         return "LOAD_FORCE";
        case USOS_CAT_ID_COMM:            return "ID_COMM";
        case USOS_CAT_ANALOG_DIGITAL_IO:  return "ANALOG_DIGITAL_IO";
        default:                          return "CUSTOM";
    }
}

const char *usos_registry_bus_str(usos_bus_type_t bus)
{
    switch (bus) {
        case USOS_BUS_GPIO:  return "GPIO";
        case USOS_BUS_I2C:   return "I2C";
        case USOS_BUS_SPI:   return "SPI";
        case USOS_BUS_UART:  return "UART";
        case USOS_BUS_ADC:   return "ADC";
        case USOS_BUS_1WIRE: return "1WIRE";
        default:             return "NONE";
    }
}

int usos_registry_init_sensors(void)
{
    int failures = 0;
    for (uint8_t i = 0U; i < s_sensor_count; ++i) {
        const usos_sensor_config_t *cfg = s_registry[i].config;
        if (cfg != NULL && cfg->init_fn != NULL) {
            void *ctx = (cfg->driver_ctx != NULL) ? cfg->driver_ctx : (void *)cfg;
            if (cfg->init_fn(ctx) != 0) {
                failures++;
            }
        }
    }
    return failures;
}
