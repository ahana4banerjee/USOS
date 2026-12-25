#ifndef SENSOR_DRIVER_TYPES_H
#define SENSOR_DRIVER_TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Common hardware driver return codes aligned with USOS observation status codes.
 */
typedef enum {
    SENSOR_DRV_OK = 0,
    SENSOR_DRV_ERR_COMM = -1,    /**< Bus NACK, checksum mismatch, or init failure */
    SENSOR_DRV_ERR_TIMEOUT = -2, /**< Peripheral or protocol response timeout */
    SENSOR_DRV_ERR_RANGE = -3    /**< Reading outside physical sensor range */
} sensor_drv_status_t;

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_DRIVER_TYPES_H */
