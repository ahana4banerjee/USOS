#ifndef USOS_SENSOR_DRIVER_H
#define USOS_SENSOR_DRIVER_H

#include "usos_types.h"
#include "sensor_driver_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Standard USOS driver vtable for Tier-2 instance-based sensor integration.
 *
 * All USOS-owned sensor drivers expose init, read, reinit, and optional reset
 * callbacks conforming to this interface so the USOS core and registry remain
 * completely independent of sensor hardware models.
 */
typedef struct {
    int (*init)(void *ctx);
    int (*read)(void *ctx, usos_sensor_sample_t *out_sample);
    int (*reinit)(void);
    int (*hw_reset)(void);
} usos_sensor_driver_ops_t;

#ifdef __cplusplus
}
#endif

#endif /* USOS_SENSOR_DRIVER_H */
