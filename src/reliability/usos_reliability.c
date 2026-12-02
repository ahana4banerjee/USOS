#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_registry.h"
#include <stddef.h>

static void trigger_recovery_if_fault(uint8_t sensor_index, uint32_t now_ms)
{
    const usos_component_health_t *ch = usos_health_engine_get_component(sensor_index);
    if (ch == NULL || ch->state != USOS_HEALTH_FAULT) {
        return;
    }

    uint32_t mask = usos_fault_detector_active_mask(sensor_index);
    for (uint8_t b = 1U; b < 32U; ++b) {
        if ((mask & (1UL << b)) != 0U) {
            usos_fault_type_t ft = (usos_fault_type_t)b;
            if (usos_recovery_is_fault_recoverable(ft)) {
                usos_recovery_on_fault(sensor_index, ft, now_ms);
                return;
            }
        }
    }
}

void usos_reliability_init(void)
{
    usos_fault_history_init();
    usos_health_engine_init(NULL);
    usos_fault_detector_init(NULL);
    usos_recovery_init();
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
        trigger_recovery_if_fault(i, now_ms);
    }

    for (uint8_t b = 1U; b <= USOS_ACTIVE_BUS_COUNT; ++b) {
        usos_fault_detector_eval_bus((usos_bus_type_t)b, now_ms);
    }

    usos_recovery_tick(now_ms);
    usos_health_engine_eval_system();
}

uint32_t usos_reliability_static_ram(void)
{
    return usos_fault_history_static_ram() +
           usos_health_engine_static_ram() +
           usos_fault_detector_static_ram();
}
