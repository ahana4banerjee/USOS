#include "usos.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern void usos_mock_set_runtime(uint32_t heap_free, uint32_t heap_min,
                                  uint32_t stack_hwm, uint16_t cpu_permille);

uint32_t usos_startup_static_ram(void) { return 1U; }

USOS_ADAPTER(
    .board = USOS_BOARD_ESP32,
    .device_id = "host-stage4-test",
    .sensors = {
        USOS_SENSOR_DHT22("dht", .min_rate_ms = 500, .max_rate_ms = 5000,
                          .adaptive_allowed = true, .wrapped_symbol = "DHT_Read"),
        USOS_SENSOR_BMP280("bmp", .min_rate_ms = 500, .max_rate_ms = 5000,
                           .adaptive_allowed = true, .wrapped_symbol = "BMP_Read")
    }
);

static void push_sensor_ev(uint8_t idx, uint32_t ts_ms, int32_t status,
                           uint32_t lat_us, float val)
{
    usos_obs_event_t ev = {
        .timestamp_ms = ts_ms,
        .status_code = status,
        .latency_us = lat_us,
        .value = val,
        .component_id = idx,
        .domain = (uint8_t)USOS_OBS_SENSOR,
        .flags = 0U,
        .channel_idx = 0U
    };
    usos_observation_process_event(&ev);
}

static bool history_contains_fault(usos_fault_type_t type)
{
    uint32_t n = usos_fault_history_count();
    for (uint32_t i = 0U; i < n; ++i) {
        usos_fault_event_t ev;
        if (usos_fault_history_get(i, &ev) && ev.fault_type == (uint8_t)type) {
            return true;
        }
    }
    return false;
}

static void test_fault_history_ring_buffer(void)
{
    usos_fault_history_init();
    assert(usos_fault_history_count() == 0U);
    assert(usos_fault_history_overwrites() == 0U);
    usos_fault_event_t empty_out;
    assert(!usos_fault_history_get(0U, &empty_out));

    /* Fill up to capacity (32) + 5 overwrites = 37 total */
    for (uint32_t i = 0U; i < (uint32_t)USOS_FAULT_HISTORY_SIZE + 5U; ++i) {
        usos_fault_event_t ev = {
            .timestamp_ms = 100U + i,
            .component_id = 0U,
            .domain = (uint8_t)USOS_OBS_SENSOR,
            .fault_type = (uint8_t)USOS_FAULT_TIMEOUT,
            .severity = (uint8_t)USOS_SEV_ERROR,
            .status_code = -2,
            .context_value = i
        };
        usos_fault_history_push(&ev);
    }

    assert(usos_fault_history_count() == (uint32_t)USOS_FAULT_HISTORY_SIZE);
    assert(usos_fault_history_total_recorded() == (uint32_t)USOS_FAULT_HISTORY_SIZE + 5U);
    assert(usos_fault_history_overwrites() == 5U);

    /* Chronological retrieval: oldest retained must be i=5 (ts=105) */
    usos_fault_event_t oldest, newest;
    assert(usos_fault_history_get(0U, &oldest));
    assert(usos_fault_history_get((uint32_t)USOS_FAULT_HISTORY_SIZE - 1U, &newest));
    assert(oldest.context_value == 5U);
    assert(newest.context_value == (uint32_t)USOS_FAULT_HISTORY_SIZE + 4U);
    printf("[PASS] test_fault_history_ring_buffer\n");
}

static void test_health_scoring_hysteresis_and_recovery(void)
{
    usos_mock_reset();
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();

    /* Normal observations -> HEALTHY, score 100 */
    for (uint32_t i = 0U; i < 4U; ++i) {
        push_sensor_ev(0U, 1000U + i * 500U, 0, 500U, 25.0f + (float)i * 0.2f);
    }
    const usos_component_health_t *ch = usos_health_engine_get_component(0U);
    assert(ch != NULL);
    assert(ch->state == USOS_HEALTH_HEALTHY);
    assert(ch->score == 100U);
    assert(ch->factors.comm_success_score == 100U);

    /* Single error -> hysteresis prevents immediate DEGRADED (consecutive_bad_for_degraded=2) */
    push_sensor_ev(0U, 3000U, -1, 500U, 0.0f);
    assert(ch->state == USOS_HEALTH_HEALTHY);

    /* Second consecutive error drops score below 80 -> DEGRADED */
    push_sensor_ev(0U, 3500U, -1, 500U, 0.0f);
    assert(ch->score < 80U);
    assert(ch->state == USOS_HEALTH_DEGRADED);

    /* Third consecutive error -> COMM_FAILURE (critical) -> FAULT */
    push_sensor_ev(0U, 4000U, -1, 500U, 0.0f);
    assert(ch->state == USOS_HEALTH_FAULT);
    assert(history_contains_fault(USOS_FAULT_COMM_FAILURE));

    /* Stage 5 recovery hook: enter RECOVERY and require consecutive_good_for_healthy (3) */
    usos_health_engine_enter_recovery(0U);
    assert(ch->state == USOS_HEALTH_RECOVERY);
    usos_health_engine_notify_recovery_result(0U, true);
    assert(ch->state == USOS_HEALTH_RECOVERY);
    usos_health_engine_notify_recovery_result(0U, true);
    assert(ch->state == USOS_HEALTH_RECOVERY);
    usos_health_engine_notify_recovery_result(0U, true);
    assert(ch->state == USOS_HEALTH_HEALTHY);
    printf("[PASS] test_health_scoring_hysteresis_and_recovery\n");
}

static void test_sensor_and_bus_fault_classes(void)
{
    usos_mock_reset();
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();

    /* 1. I2C NACK / Timeout / Bus Unavailable on BMP280 (index 1, I2C) */
    push_sensor_ev(1U, 1000U, -2, 1000U, 0.0f);
    push_sensor_ev(1U, 1500U, -2, 1000U, 0.0f);
    push_sensor_ev(1U, 2000U, -2, 1000U, 0.0f);
    assert(history_contains_fault(USOS_FAULT_TIMEOUT));
    assert(history_contains_fault(USOS_FAULT_BUS_NACK));
    assert(history_contains_fault(USOS_FAULT_BUS_UNAVAILABLE));
    assert(history_contains_fault(USOS_FAULT_COMM_FAILURE));

    /* Deduplication check: 2 more identical errors should NOT duplicate COMM_FAILURE */
    uint32_t before = usos_fault_history_total_recorded();
    push_sensor_ev(1U, 2500U, -2, 1000U, 0.0f);
    push_sensor_ev(1U, 3000U, -2, 1000U, 0.0f);
    assert(usos_fault_history_total_recorded() == before);

    /* 2. NaN, Out-of-range, and Stuck readings on DHT22 (index 0) */
    push_sensor_ev(0U, 3500U, 0, 500U, NAN);
    assert(history_contains_fault(USOS_FAULT_NAN_VALUE));

    push_sensor_ev(0U, 4000U, 0, 500U, 150.0f);
    push_sensor_ev(0U, 4500U, 0, 500U, 150.0f);
    assert(history_contains_fault(USOS_FAULT_OUT_OF_RANGE));

    for (uint32_t i = 0U; i < 4U; ++i) {
        push_sensor_ev(0U, 5000U + i * 500U, 0, 500U, 150.0f);
    }
    assert(history_contains_fault(USOS_FAULT_STUCK_VALUE));

    /* 3. Excessive latency */
    push_sensor_ev(0U, 8000U, 0, 2000000U, 25.0f);
    push_sensor_ev(0U, 8500U, 0, 2000000U, 25.5f);
    assert(history_contains_fault(USOS_FAULT_EXCESSIVE_LATENCY));
    printf("[PASS] test_sensor_and_bus_fault_classes\n");
}

static void test_runtime_memory_and_stack_faults(void)
{
    usos_mock_reset();
    assert(usos_registry_init(&__usos_adapter_config) == 0);
    usos_observation_init();
    usos_reliability_init();

    /* Low heap (< 16384B), low stack (< 256B), CPU starvation (>= 950 permille) */
    usos_mock_set_runtime(12000U, 12000U, 128U, 980U);
    usos_observation_tick(1000U);

    assert(history_contains_fault(USOS_FAULT_LOW_HEAP));
    assert(history_contains_fault(USOS_FAULT_STACK_PRESSURE));
    assert(history_contains_fault(USOS_FAULT_TASK_STARVATION));

    const usos_system_health_t *sys = usos_health_engine_get_system();
    assert(sys->factors.runtime_score < 100U);
    assert(sys->factors.memory_score == 10U);
    printf("[PASS] test_runtime_memory_and_stack_faults\n");
}

int main(void)
{
    test_fault_history_ring_buffer();
    test_health_scoring_hysteresis_and_recovery();
    test_sensor_and_bus_fault_classes();
    test_runtime_memory_and_stack_faults();
    printf("All Stage 4 host unit tests passed.\n");
    return 0;
}
