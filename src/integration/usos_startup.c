#include "usos_types.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_adaptive.h"
#include "usos_telemetry.h"
#include "usos_pal_rtos.h"
#include "usos_pal_platform.h"
#include <stdbool.h>
#include <stddef.h>

extern const usos_adapter_config_t __usos_adapter_config;
extern void __real_app_main(void);
extern void usos_adapter_poll_due(uint32_t now_ms);

static bool s_usos_initialized = false;

uint32_t usos_startup_static_ram(void)
{
    return (uint32_t)sizeof(s_usos_initialized);
}

static void usos_supervisor_task(void *arg)
{
    (void)arg;
    usos_obs_event_t ev;

    /* Event-driven: waits on observation queue; polls bundled read_fn sensors if due */
    for (;;) {
        uint32_t now_ms = usos_pal_tick_ms();
        usos_adapter_poll_due(now_ms);
        if (usos_pal_obs_queue_recv(&ev, 200U)) {
            usos_observation_process_event(&ev);
        }
        now_ms = usos_pal_tick_ms();
        usos_observation_tick(now_ms);
        usos_telemetry_tick(now_ms);
    }
}

/**
 * @brief Linker-wrapped entry point replacing direct call to app_main().
 * Guarantees queues/registry initialize before usos_task starts, and
 * invokes __real_app_main() exactly once.
 */
void __wrap_app_main(void)
{
    if (!s_usos_initialized) {
        if (usos_registry_init(&__usos_adapter_config) != 0) {
            usos_pal_log("USOS", "FATAL: Invalid USOS_ADAPTER configuration");
            return;
        }
        usos_observation_init();
        usos_reliability_init();
        usos_adaptive_init(NULL);
        usos_telemetry_init(NULL);
        if (usos_pal_rtos_init() != 0) {
            usos_pal_log("USOS", "FATAL: RTOS PAL init failed");
            return;
        }
        (void)usos_registry_init_sensors();
        if (usos_pal_task_start(usos_supervisor_task, NULL) != 0) {
            usos_pal_log("USOS", "FATAL: Failed to start usos_task");
            return;
        }
        usos_telemetry_start();
        s_usos_initialized = true;
        usos_pal_log("USOS", "Initialized (%u sensors registered)",
                     (unsigned)usos_registry_count());
        usos_platform_info_t pinfo;
        if (usos_pal_platform_get_info(&pinfo) == 0) {
            usos_pal_log("USOS_PAL", "mcu=%s rev=%u cores=%u board=%s validated=%d caps=0x%04lx",
                         usos_pal_platform_mcu_str(pinfo.mcu),
                         (unsigned)pinfo.chip_revision,
                         (unsigned)pinfo.cpu_cores,
                         usos_pal_platform_board_str(pinfo.board),
                         pinfo.board_validated ? 1 : 0,
                         (unsigned long)pinfo.capabilities);
        }
    }

    __real_app_main();
}
