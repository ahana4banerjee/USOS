#include "usos_builtin_adapters.h"
#include "usos_registry.h"
#include "sensor_driver_types.h"
#include "dht22_driver.h"
#include "bmp280_driver.h"
#include "hcsr04_driver.h"
#include "ldr_driver.h"
#include "ds18b20_driver.h"
#include "bmp180_driver.h"
#include "ntc_driver.h"
#include "mpu6050_driver.h"
#include "pir_hcsr501_driver.h"
#include "potentiometer_driver.h"
#include "joystick_driver.h"
#include "pushbutton_driver.h"
#include "mq2_driver.h"
#include "hx711_driver.h"
#include "mfrc522_driver.h"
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

static int find_slot_by_cfg(const usos_sensor_config_t *scfg,
                            const usos_sensor_config_t *slots[USOS_MAX_SENSORS],
                            uint8_t *slot_count)
{
    if (scfg == NULL) {
        return 0;
    }
    for (uint8_t i = 0U; i < *slot_count; ++i) {
        if (slots[i] == scfg) {
            return (int)i;
        }
    }
    if (*slot_count >= USOS_MAX_SENSORS) {
        return -1;
    }
    int idx = (int)(*slot_count);
    slots[*slot_count] = scfg;
    (*slot_count)++;
    return idx;
}

static uint8_t map_gpio_to_adc1_channel(uint16_t gpio_or_chan)
{
    switch (gpio_or_chan) {
        case 36U: return 0U;
        case 37U: return 1U;
        case 38U: return 2U;
        case 39U: return 3U;
        case 32U: return 4U;
        case 33U: return 5U;
        case 34U: return 6U;
        case 35U: return 7U;
        default:
            return (gpio_or_chan <= 7U) ? (uint8_t)gpio_or_chan : 6U;
    }
}

/* ======================== EXISTING 4 SENSORS ======================== */

int usos_builtin_dht22_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) { scfg = find_first_by_type(USOS_SENSOR_DHT22); }
    dht22_config_t cfg = {
        .data_gpio = (scfg != NULL && scfg->address_or_pin != 0U)
                         ? (gpio_num_t)scfg->address_or_pin : GPIO_NUM_4
    };
    return dht22_driver_init(&cfg);
}

int usos_builtin_dht22_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    float temp = 0.0f, hum = 0.0f;
    int rc = dht22_driver_read(&temp, &hum);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = temp, .valid = (rc == SENSOR_DRV_OK), .unit = "C" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = hum,  .valid = (rc == SENSOR_DRV_OK), .unit = "%" };
    return rc;
}

int usos_builtin_dht22_reinit(void) { return dht22_driver_reinit(); }

int usos_builtin_bmp280_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) { scfg = find_first_by_type(USOS_SENSOR_BMP280); }
    bmp280_config_t cfg = {
        .i2c_port = (scfg != NULL) ? (i2c_port_num_t)scfg->bus_port : I2C_NUM_0,
        .sda_gpio = GPIO_NUM_21,
        .scl_gpio = GPIO_NUM_22,
        .dev_addr = (scfg != NULL && scfg->address_or_pin != 0U) ? (uint8_t)scfg->address_or_pin : 0x76U,
        .clk_speed_hz = 100000U
    };
    return bmp280_driver_init(&cfg);
}

int usos_builtin_bmp280_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    float press = 0.0f, temp = 0.0f;
    int rc = bmp280_driver_read(&press, &temp);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = press, .valid = (rc == SENSOR_DRV_OK), .unit = "hPa" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = temp,  .valid = (rc == SENSOR_DRV_OK), .unit = "C" };
    return rc;
}

int usos_builtin_bmp280_reinit(void) { return bmp280_driver_reinit(); }

int usos_builtin_hcsr04_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) { scfg = find_first_by_type(USOS_SENSOR_HCSR04); }
    hcsr04_config_t cfg = {
        .trig_gpio = (scfg != NULL && scfg->address_or_pin != 0U) ? (gpio_num_t)scfg->address_or_pin : GPIO_NUM_5,
        .echo_gpio = (scfg != NULL && scfg->echo_or_aux_pin != 0U) ? (gpio_num_t)scfg->echo_or_aux_pin : GPIO_NUM_18
    };
    return hcsr04_driver_init(&cfg);
}

int usos_builtin_hcsr04_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    float dist = 0.0f;
    int rc = hcsr04_driver_read(&dist);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = dist, .valid = (rc == SENSOR_DRV_OK), .unit = "cm" };
    return rc;
}

int usos_builtin_hcsr04_reinit(void) { return hcsr04_driver_reinit(); }

int usos_builtin_ldr_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    if (scfg == NULL) { scfg = find_first_by_type(USOS_SENSOR_LDR); }
    ldr_config_t cfg = {
        .unit = ADC_UNIT_1,
        .channel = (scfg != NULL) ? (adc_channel_t)map_gpio_to_adc1_channel(scfg->address_or_pin) : ADC_CHANNEL_6,
        .atten = ADC_ATTEN_DB_12
    };
    return ldr_driver_init(&cfg);
}

int usos_builtin_ldr_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    (void)ctx;
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    float raw = 0.0f;
    int rc = ldr_driver_read_raw(&raw, NULL);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = raw, .valid = (rc == SENSOR_DRV_OK), .unit = "ADC" };
    return rc;
}

int usos_builtin_ldr_reinit(void) { return ldr_driver_reinit(); }

/* ======================== DS18B20 ======================== */

static ds18b20_dev_t s_ds_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_ds_cfgs[USOS_MAX_SENSORS];
static uint8_t s_ds_cnt = 0U;

int usos_builtin_ds18b20_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_ds_cfgs, &s_ds_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    ds18b20_config_t cfg = {
        .data_pin = (scfg != NULL && scfg->address_or_pin != 0U) ? scfg->address_or_pin : 15U,
        .use_rom = false
    };
    return ds18b20_driver_init(&s_ds_devs[slot], &cfg);
}

int usos_builtin_ds18b20_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_ds_cfgs, &s_ds_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    float temp = 0.0f;
    int rc = ds18b20_driver_read(&s_ds_devs[slot], &temp);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = temp, .valid = (rc == SENSOR_DRV_OK), .unit = "C" };
    return rc;
}

int usos_builtin_ds18b20_reinit(void)
{
    return (s_ds_cnt > 0U) ? ds18b20_driver_reinit(&s_ds_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== BMP180 ======================== */

static bmp180_dev_t s_bmp180_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_bmp180_cfgs[USOS_MAX_SENSORS];
static uint8_t s_bmp180_cnt = 0U;

int usos_builtin_bmp180_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_bmp180_cfgs, &s_bmp180_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    bmp180_config_t cfg = {
        .i2c_port = (scfg != NULL) ? scfg->bus_port : 0U,
        .sda_pin = 21U,
        .scl_pin = 22U,
        .dev_addr = (scfg != NULL && scfg->address_or_pin != 0U) ? (uint8_t)scfg->address_or_pin : 0x77U,
        .oss = 0U
    };
    return bmp180_driver_init(&s_bmp180_devs[slot], &cfg);
}

int usos_builtin_bmp180_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_bmp180_cfgs, &s_bmp180_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    float press = 0.0f, temp = 0.0f;
    int rc = bmp180_driver_read(&s_bmp180_devs[slot], &press, &temp);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = press, .valid = (rc == SENSOR_DRV_OK), .unit = "hPa" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = temp,  .valid = (rc == SENSOR_DRV_OK), .unit = "C" };
    return rc;
}

int usos_builtin_bmp180_reinit(void)
{
    return (s_bmp180_cnt > 0U) ? bmp180_driver_reinit(&s_bmp180_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== NTC THERMISTOR ======================== */

static ntc_dev_t s_ntc_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_ntc_cfgs[USOS_MAX_SENSORS];
static uint8_t s_ntc_cnt = 0U;

int usos_builtin_ntc_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_ntc_cfgs, &s_ntc_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    ntc_config_t cfg = {
        .adc_unit = 0U,
        .adc_channel = (scfg != NULL) ? map_gpio_to_adc1_channel(scfg->address_or_pin) : 6U,
        .r_series_ohm = 10000.0f,
        .r_nominal_ohm = 10000.0f,
        .t_nominal_c = 25.0f,
        .beta_k = 3950.0f
    };
    return ntc_driver_init(&s_ntc_devs[slot], &cfg);
}

int usos_builtin_ntc_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_ntc_cfgs, &s_ntc_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    float temp = 0.0f;
    int rc = ntc_driver_read(&s_ntc_devs[slot], &temp);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = temp, .valid = (rc == SENSOR_DRV_OK), .unit = "C" };
    return rc;
}

int usos_builtin_ntc_reinit(void)
{
    return (s_ntc_cnt > 0U) ? ntc_driver_reinit(&s_ntc_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== MPU6050 ======================== */

static mpu6050_dev_t s_mpu_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_mpu_cfgs[USOS_MAX_SENSORS];
static uint8_t s_mpu_cnt = 0U;

int usos_builtin_mpu6050_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_mpu_cfgs, &s_mpu_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    mpu6050_config_t cfg = {
        .i2c_port = (scfg != NULL) ? scfg->bus_port : 0U,
        .sda_pin = 21U,
        .scl_pin = 22U,
        .dev_addr = (scfg != NULL && scfg->address_or_pin != 0U) ? (uint8_t)scfg->address_or_pin : 0x68U
    };
    return mpu6050_driver_init(&s_mpu_devs[slot], &cfg);
}

int usos_builtin_mpu6050_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_mpu_cfgs, &s_mpu_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    mpu6050_data_t d = {0};
    int rc = mpu6050_driver_read(&s_mpu_devs[slot], &d);
    bool ok = (rc == SENSOR_DRV_OK);
    out_sample->status_code = rc;
    out_sample->channel_count = 7U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.accel_ms2[0], .valid = ok, .unit = "m/s2" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.accel_ms2[1], .valid = ok, .unit = "m/s2" };
    out_sample->channels[2] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.accel_ms2[2], .valid = ok, .unit = "m/s2" };
    out_sample->channels[3] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.gyro_dps[0],  .valid = ok, .unit = "dps" };
    out_sample->channels[4] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.gyro_dps[1],  .valid = ok, .unit = "dps" };
    out_sample->channels[5] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.gyro_dps[2],  .valid = ok, .unit = "dps" };
    out_sample->channels[6] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = d.temp_c,       .valid = ok, .unit = "C" };
    return rc;
}

int usos_builtin_mpu6050_reinit(void)
{
    return (s_mpu_cnt > 0U) ? mpu6050_driver_reinit(&s_mpu_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== PIR HC-SR501 ======================== */

static pir_dev_t s_pir_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_pir_cfgs[USOS_MAX_SENSORS];
static uint8_t s_pir_cnt = 0U;

int usos_builtin_pir_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_pir_cfgs, &s_pir_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    pir_config_t cfg = {
        .gpio_pin = (scfg != NULL && scfg->address_or_pin != 0U) ? scfg->address_or_pin : 13U,
        .warmup_ms = 2000U
    };
    return pir_driver_init(&s_pir_devs[slot], &cfg);
}

int usos_builtin_pir_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_pir_cfgs, &s_pir_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    bool motion = false, stable = false;
    int rc = pir_driver_read(&s_pir_devs[slot], &motion, &stable);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_BOOL, .val.b = motion, .valid = (rc == SENSOR_DRV_OK && stable), .unit = "bool" };
    return rc;
}

int usos_builtin_pir_reinit(void)
{
    return (s_pir_cnt > 0U) ? pir_driver_reinit(&s_pir_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== POTENTIOMETER ======================== */

static pot_dev_t s_pot_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_pot_cfgs[USOS_MAX_SENSORS];
static uint8_t s_pot_cnt = 0U;

int usos_builtin_pot_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_pot_cfgs, &s_pot_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    pot_config_t cfg = {
        .adc_unit = 0U,
        .adc_channel = (scfg != NULL) ? map_gpio_to_adc1_channel(scfg->address_or_pin) : 6U
    };
    return pot_driver_init(&s_pot_devs[slot], &cfg);
}

int usos_builtin_pot_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_pot_cfgs, &s_pot_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    int32_t raw = 0;
    float pct = 0.0f;
    int rc = pot_driver_read(&s_pot_devs[slot], &raw, &pct);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_INT32, .val.i = raw, .valid = (rc == SENSOR_DRV_OK), .unit = "ADC" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = pct, .valid = (rc == SENSOR_DRV_OK), .unit = "%" };
    return rc;
}

int usos_builtin_pot_reinit(void)
{
    return (s_pot_cnt > 0U) ? pot_driver_reinit(&s_pot_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== JOYSTICK ======================== */

static joystick_dev_t s_joy_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_joy_cfgs[USOS_MAX_SENSORS];
static uint8_t s_joy_cnt = 0U;

int usos_builtin_joystick_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_joy_cfgs, &s_joy_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    joystick_config_t cfg = {
        .adc_unit = 0U,
        .x_channel = (scfg != NULL) ? map_gpio_to_adc1_channel(scfg->address_or_pin) : 6U,
        .y_channel = (scfg != NULL && scfg->echo_or_aux_pin != 0U) ? map_gpio_to_adc1_channel(scfg->echo_or_aux_pin) : 7U,
        .btn_pin = 25U,
        .btn_active_low = true
    };
    return joystick_driver_init(&s_joy_devs[slot], &cfg);
}

int usos_builtin_joystick_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_joy_cfgs, &s_joy_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    int32_t x = 0, y = 0;
    bool btn = false;
    int rc = joystick_driver_read(&s_joy_devs[slot], &x, &y, &btn);
    bool ok = (rc == SENSOR_DRV_OK);
    out_sample->status_code = rc;
    out_sample->channel_count = 3U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_INT32, .val.i = x,   .valid = ok, .unit = "ADC" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_INT32, .val.i = y,   .valid = ok, .unit = "ADC" };
    out_sample->channels[2] = (usos_channel_value_t){ .type = USOS_VAL_BOOL,  .val.b = btn, .valid = ok, .unit = "bool" };
    return rc;
}

int usos_builtin_joystick_reinit(void)
{
    return (s_joy_cnt > 0U) ? joystick_driver_reinit(&s_joy_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== PUSHBUTTON ======================== */

static pushbutton_dev_t s_btn_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_btn_cfgs[USOS_MAX_SENSORS];
static uint8_t s_btn_cnt = 0U;

int usos_builtin_pushbutton_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_btn_cfgs, &s_btn_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    pushbutton_config_t cfg = {
        .gpio_pin = (scfg != NULL && scfg->address_or_pin != 0U) ? scfg->address_or_pin : 26U,
        .active_low = true,
        .debounce_ms = 20U
    };
    return pushbutton_driver_init(&s_btn_devs[slot], &cfg);
}

int usos_builtin_pushbutton_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_btn_cfgs, &s_btn_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    bool pressed = false;
    int rc = pushbutton_driver_read(&s_btn_devs[slot], &pressed);
    out_sample->status_code = rc;
    out_sample->channel_count = 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_BOOL, .val.b = pressed, .valid = (rc == SENSOR_DRV_OK), .unit = "bool" };
    return rc;
}

int usos_builtin_pushbutton_reinit(void)
{
    return (s_btn_cnt > 0U) ? pushbutton_driver_reinit(&s_btn_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== MQ-2 ======================== */

static mq2_dev_t s_mq2_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_mq2_cfgs[USOS_MAX_SENSORS];
static uint8_t s_mq2_cnt = 0U;

int usos_builtin_mq2_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_mq2_cfgs, &s_mq2_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    mq2_config_t cfg = {
        .adc_unit = 0U,
        .adc_channel = (scfg != NULL) ? map_gpio_to_adc1_channel(scfg->address_or_pin) : 5U
    };
    return mq2_driver_init(&s_mq2_devs[slot], &cfg);
}

int usos_builtin_mq2_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_mq2_cfgs, &s_mq2_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    int32_t raw = 0;
    float volts = 0.0f;
    int rc = mq2_driver_read(&s_mq2_devs[slot], &raw, &volts);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_INT32, .val.i = raw,   .valid = (rc == SENSOR_DRV_OK), .unit = "ADC" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = volts, .valid = (rc == SENSOR_DRV_OK), .unit = "V" };
    return rc;
}

int usos_builtin_mq2_reinit(void)
{
    return (s_mq2_cnt > 0U) ? mq2_driver_reinit(&s_mq2_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== HX711 ======================== */

static hx711_dev_t s_hx_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_hx_cfgs[USOS_MAX_SENSORS];
static uint8_t s_hx_cnt = 0U;

int usos_builtin_hx711_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_hx_cfgs, &s_hx_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    hx711_config_t cfg = {
        .dout_pin = (scfg != NULL && scfg->address_or_pin != 0U) ? scfg->address_or_pin : 16U,
        .sck_pin = (scfg != NULL && scfg->echo_or_aux_pin != 0U) ? scfg->echo_or_aux_pin : 17U,
        .gain_pulses = 1U,
        .tare_offset = 0,
        .scale_counts_per_unit = 0.0f
    };
    return hx711_driver_init(&s_hx_devs[slot], &cfg);
}

int usos_builtin_hx711_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_hx_cfgs, &s_hx_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    int32_t raw = 0;
    float weight = 0.0f;
    bool w_valid = false;
    int rc = hx711_driver_read(&s_hx_devs[slot], &raw, &weight, &w_valid);
    out_sample->status_code = rc;
    out_sample->channel_count = w_valid ? 2U : 1U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_INT32, .val.i = raw,    .valid = (rc == SENSOR_DRV_OK), .unit = "counts" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_FLOAT, .val.f = weight, .valid = (rc == SENSOR_DRV_OK && w_valid), .unit = "g" };
    return rc;
}

int usos_builtin_hx711_reinit(void)
{
    return (s_hx_cnt > 0U) ? hx711_driver_reinit(&s_hx_devs[0]) : SENSOR_DRV_ERR_COMM;
}

/* ======================== MFRC522 ======================== */

static mfrc522_dev_t s_rfid_devs[USOS_MAX_SENSORS];
static const usos_sensor_config_t *s_rfid_cfgs[USOS_MAX_SENSORS];
static uint8_t s_rfid_cnt = 0U;

int usos_builtin_mfrc522_init(void *ctx)
{
    const usos_sensor_config_t *scfg = (const usos_sensor_config_t *)ctx;
    int slot = find_slot_by_cfg(scfg, s_rfid_cfgs, &s_rfid_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    mfrc522_config_t cfg = {
        .spi_host = (scfg != NULL && scfg->bus_port != 0U) ? scfg->bus_port : 1U,
        .mosi_pin = 23U,
        .miso_pin = 19U,
        .sclk_pin = 18U,
        .cs_pin = (scfg != NULL && scfg->address_or_pin != 0U) ? scfg->address_or_pin : 5U,
        .rst_pin = (scfg != NULL && scfg->echo_or_aux_pin != 0U) ? scfg->echo_or_aux_pin : 0xFFFFU
    };
    return mfrc522_driver_init(&s_rfid_devs[slot], &cfg);
}

int usos_builtin_mfrc522_read(void *ctx, usos_sensor_sample_t *out_sample)
{
    if (out_sample == NULL) { return SENSOR_DRV_ERR_COMM; }
    int slot = find_slot_by_cfg((const usos_sensor_config_t *)ctx, s_rfid_cfgs, &s_rfid_cnt);
    if (slot < 0) { return SENSOR_DRV_ERR_COMM; }
    bool present = false;
    int32_t uid = 0;
    int rc = mfrc522_driver_read(&s_rfid_devs[slot], &present, &uid);
    bool ok = (rc == SENSOR_DRV_OK);
    out_sample->status_code = rc;
    out_sample->channel_count = 2U;
    out_sample->channels[0] = (usos_channel_value_t){ .type = USOS_VAL_BOOL,  .val.b = present, .valid = ok, .unit = "bool" };
    out_sample->channels[1] = (usos_channel_value_t){ .type = USOS_VAL_INT32, .val.i = uid,     .valid = ok, .unit = "uid" };
    return rc;
}

int usos_builtin_mfrc522_reinit(void)
{
    return (s_rfid_cnt > 0U) ? mfrc522_driver_reinit(&s_rfid_devs[0]) : SENSOR_DRV_ERR_COMM;
}

int usos_builtin_mfrc522_hw_reset(void)
{
    return (s_rfid_cnt > 0U) ? mfrc522_driver_hw_reset(&s_rfid_devs[0]) : SENSOR_DRV_ERR_COMM;
}
