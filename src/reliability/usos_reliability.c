#include "usos_reliability.h"
#include "usos_registry.h"
#include <stddef.h>

void usos_reliability_init(void)
{
    usos_fault_history_init();
    usos_health_engine_init(NULL);
    usos_fault_detector_init(NULL);
}

void usos_reliability_on_sensor_event(uint8_t sensor_index, uint32_t now_ms)
{
    if (sensor_index >= usos_registry_count()) {
        return;
    }

    const usos_sensor_entry_t *entry = usos_registry_get(sensor_index);
    bool critical = usos_fault_detector_eval_sensor(sensor_index, now_ms);
    if (entry != NULL && entry->config != NULL) {
        usos_fault_detector_eval_bus(entry->config->bus, now_ms);
    }
    usos_health_engine_eval_sensor(sensor_index, critical);
    usos_health_engine_eval_system();
}

void usos_reliability_tick(uint32_t now_ms)
{
    usos_fault_detector_eval_runtime(now_ms);

    uint8_t count = usos_registry_count();
    for (uint8_t i = 0U; i < count; ++i) {
        bool critical = usos_fault_detector_eval_sensor(i, now_ms);
        usos_health_engine_eval_sensor(i, critical);
    }

    for (uint8_t b = 1U; b <= USOS_ACTIVE_BUS_COUNT; ++b) {
        usos_fault_detector_eval_bus((usos_bus_type_t)b, now_ms);
    }

    usos_health_engine_eval_system();
}

uint32_t usos_reliability_static_ram(void)
{
    return usos_fault_history_static_ram() +
           usos_health_engine_static_ram() +
           usos_fault_detector_static_ram();
}
