#include "usos_builtin_adapters.h"
#include "usos_registry.h"
#include "sensor_driver_types.h"
#include "dht22_driver.h"
#include "bmp280_driver.h"
#include "hcsr04_driver.h"
#include "ldr_driver.h"
#include <stddef.h>

static const usos_sensor_config_t *find_first_by_type(usos_sensor_type_t type)
{
    uint8_t n = usos_registry_count();
    for (uint8_t i = 0U; i < n; ++i) {
        usos_sensor_entry_t *e = usos_registry_get(i);
        if (e != NULL && e->config != NULL && e->config->type == type) {
            return e->config;
        }
    }
    return NULL;
}

static adc_channel_t map_gpio_to_adc1_channel(uint16_t gpio_or_chan)
{
    switch (gpio_or_chan) {
        case 36U: return ADC_CHANNEL_0;
        case 37U: return ADC_CHANNEL_1;
        case 38U: return ADC_CHANNEL_2;
        case 39U: return ADC_CHANNEL_3;
        case 32U: return ADC_CHANNEL_4;
        case 33U: return ADC_CHANNEL_5;
        case 34U: return ADC_CHANNEL_6;
        case 35U: return ADC_CHANNEL_7;
        default:
            return (gpio_or_chan <= 7U) ? (adc_channel_t)gpio_or_chan : ADC_CHANNEL_6;
    }
}

/* --- DHT22 --- */

int usos_builtin_dht22_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) {
        scfg = find_first_by_type(USOS_SENSOR_DHT22);
    }
    dht22_config_t cfg = {
        .data_gpio = (scfg != NULL && scfg->address_or_pin != 0U)
                         ? (gpio_num_t)scfg->address_or_pin
                         : GPIO_NUM_4
    };
    return dht22_driver_init(&cfg);
}

int usos_builtin_dht22_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    float temp = 0.0f;
    float hum = 0.0f;
    int rc = dht22_driver_read(&temp, &hum);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;

    out_sample->channels[0].type = USOS_VAL_FLOAT;
    out_sample->channels[0].val.f = temp;
    out_sample->channels[0].valid = (rc == SENSOR_DRV_OK);
    out_sample->channels[0].unit = "C";

    out_sample->channels[1].type = USOS_VAL_FLOAT;
    out_sample->channels[1].val.f = hum;
    out_sample->channels[1].valid = (rc == SENSOR_DRV_OK);
    out_sample->channels[1].unit = "%";
    return rc;
}

int usos_builtin_dht22_reinit(void)
{
    return dht22_driver_reinit();
}

/* --- BMP280 --- */

int usos_builtin_bmp280_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) {
        scfg = find_first_by_type(USOS_SENSOR_BMP280);
    }
    bmp280_config_t cfg = {
        .i2c_port = (scfg != NULL) ? (i2c_port_num_t)scfg->bus_port : I2C_NUM_0,
        .sda_gpio = GPIO_NUM_21,
        .scl_gpio = GPIO_NUM_22,
        .dev_addr = (scfg != NULL && scfg->address_or_pin != 0U)
                        ? (uint8_t)scfg->address_or_pin
                        : 0x76U,
        .clk_speed_hz = 100000U
    };
    return bmp280_driver_init(&cfg);
}

int usos_builtin_bmp280_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    float press = 0.0f;
    float temp = 0.0f;
    int rc = bmp280_driver_read(&press, &temp);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;

    out_sample->channels[0].type = USOS_VAL_FLOAT;
    out_sample->channels[0].val.f = press;
    out_sample->channels[0].valid = (rc == SENSOR_DRV_OK);
    out_sample->channels[0].unit = "hPa";
    return rc;
}

int usos_builtin_bmp280_reinit(void)
{
    return bmp280_driver_reinit();
}

/* --- HC-SR04 --- */

int usos_builtin_hcsr04_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) {
        scfg = find_first_by_type(USOS_SENSOR_HCSR04);
    }
    hcsr04_config_t cfg = {
        .trig_gpio = (scfg != NULL && scfg->address_or_pin != 0U)
                         ? (gpio_num_t)scfg->address_or_pin
                         : GPIO_NUM_5,
        .echo_gpio = (scfg != NULL && scfg->echo_or_aux_pin != 0U)
                         ? (gpio_num_t)scfg->echo_or_aux_pin
                         : GPIO_NUM_18
    };
    return hcsr04_driver_init(&cfg);
}

int usos_builtin_hcsr04_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    float dist = 0.0f;
    int rc = hcsr04_driver_read(&dist);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;

    out_sample->channels[0].type = USOS_VAL_FLOAT;
    out_sample->channels[0].val.f = dist;
    out_sample->channels[0].valid = (rc == SENSOR_DRV_OK);
    out_sample->channels[0].unit = "cm";
    return rc;
}

int usos_builtin_hcsr04_reinit(void)
{
    return hcsr04_driver_reinit();
}

/* --- LDR --- */

int usos_builtin_ldr_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) {
        scfg = find_first_by_type(USOS_SENSOR_LDR);
    }
    ldr_config_t cfg = {
        .unit = ADC_UNIT_1,
        .channel = (scfg != NULL) ? map_gpio_to_adc1_channel(scfg->address_or_pin) : ADC_CHANNEL_6,
        .atten = ADC_ATTEN_DB_12
    };
    return ldr_driver_init(&cfg);
}

int usos_builtin_ldr_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) {
        return SENSOR_DRV_ERR_COMM;
    }
    float raw = 0.0f;
    int rc = ldr_driver_read_raw(&raw, NULL);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;

    out_sample->channels[0].type = USOS_VAL_FLOAT;
    out_sample->channels[0].val.f = raw;
    out_sample->channels[0].valid = (rc == SENSOR_DRV_OK);
    out_sample->channels[0].unit = "raw";
    return rc;
}

int usos_builtin_ldr_reinit(void)
{
    return ldr_driver_reinit();
}
