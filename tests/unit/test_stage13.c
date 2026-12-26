#include "usos.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_recovery.h"
#include "usos_adaptive.h"
#include "usos_sensor_monitor.h"
#include "usos_hw_monitor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern uint32_t usos_startup_static_ram(void);
uint32_t usos_startup_static_ram(void) { return 1U; }

typedef struct {
    int init_calls;
    int read_calls;
    int next_rc;
    float base_val;
    uint32_t tick;
    uint8_t channel_count;
    usos_sensor_type_t type;
    bool is_bool;
} s13_mock_ctx_t;

static s13_mock_ctx_t s_ctx[USOS_MAX_SENSORS];

static int s13_init_fn(void *ctx)
{
    s13_mock_ctx_t *m = (s13_mock_ctx_t *)ctx;
    if (m != NULL) {
        m->init_calls++;
    }
    return 0;
}

static int s13_read_fn(void *ctx, usos_sensor_sample_t *out_sample)
{
    s13_mock_ctx_t *m = (s13_mock_ctx_t *)ctx;
    m->read_calls++;
    m->tick++;
    out_sample->status_code = m->next_rc;
    out_sample->channel_count = m->channel_count;
    float delta = (float)(m->tick % 5U) * 0.5f;
    for (uint8_t ch = 0U; ch < m->channel_count; ++ch) {
        out_sample->channels[ch].type = USOS_VAL_FLOAT;
        out_sample->channels[ch].valid = (m->next_rc == 0);
        out_sample->channels[ch].unit = "U";
        if (m->is_bool) {
            out_sample->channels[ch].val.f = (float)(m->tick % 2U);
        } else if (m->type == USOS_SENSOR_BMP180 && ch == 1U) {
            out_sample->channels[ch].val.f = 24.0f + delta;
        } else if (m->type == USOS_SENSOR_DHT22 && ch == 1U) {
            out_sample->channels[ch].val.f = 50.0f + delta;
        } else if (m->type == USOS_SENSOR_JOYSTICK && ch == 2U) {
            out_sample->channels[ch].val.f = (float)(m->tick % 2U);
        } else if (m->type == USOS_SENSOR_MFRC522 && ch == 0U) {
            out_sample->channels[ch].val.f = (float)(m->tick % 2U);
        } else if (m->type == USOS_SENSOR_MFRC522 && ch == 1U) {
            out_sample->channels[ch].val.f = 12345.0f + delta;
        } else if (m->type == USOS_SENSOR_POTENTIOMETER && ch == 1U) {
            out_sample->channels[ch].val.f = 50.0f + delta;
        } else if (m->type == USOS_SENSOR_MQ2 && ch == 1U) {
            out_sample->channels[ch].val.f = 1.5f + delta * 0.1f;
        } else {
            out_sample->channels[ch].val.f = m->base_val + delta;
        }
    }
    return m->next_rc;
}

static void drain_obs_queue(void)
{
    usos_obs_event_t ev;
    while (usos_pal_obs_queue_recv(&ev, 0U)) {
        usos_observation_process_event(&ev);
    }
}

static void init_pipeline(const usos_adapter_config_t *cfg)
{
    usos_mock_reset();
    usos_mock_set_time_ms(100U);
    assert(usos_registry_init(cfg) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_recovery_init();
    usos_adaptive_init(NULL);
    assert(usos_registry_init_sensors() == 0);
}

static usos_adapter_config_t s_cfg;

static void run_scale_test(uint8_t target_count)
{
    usos_adapter_config_t init_cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage13-scale-test",
        .sensors = {
            USOS_SENSOR_DHT22("s0_dht",         .address_or_pin = 4U,    .min_rate_ms = 2000U, .max_rate_ms = 10000U, .driver_ctx = &s_ctx[0],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_BMP180("s1_bmp180",     .bus_port = 0U, .address_or_pin = 0x77U, .min_rate_ms = 500U, .max_rate_ms = 5000U, .driver_ctx = &s_ctx[1], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_MPU6050("s2_mpu",       .bus_port = 0U, .address_or_pin = 0x68U, .required_rate_ms = 200U, .driver_ctx = &s_ctx[2], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_HCSR04("s3_hcsr",       .address_or_pin = 5U, .echo_or_aux_pin = 18U, .required_rate_ms = 500U, .driver_ctx = &s_ctx[3], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_LDR("s4_ldr",           .address_or_pin = 34U,   .min_rate_ms = 500U,  .max_rate_ms = 5000U, .driver_ctx = &s_ctx[4],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_NTC_THERMISTOR("s5_ntc", .address_or_pin = 35U,  .min_rate_ms = 500U,  .max_rate_ms = 5000U, .driver_ctx = &s_ctx[5],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_MQ2("s6_mq2",           .address_or_pin = 33U,   .min_rate_ms = 500U,  .max_rate_ms = 5000U, .driver_ctx = &s_ctx[6],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_POTENTIOMETER("s7_pot1", .address_or_pin = 32U,  .min_rate_ms = 200U,  .max_rate_ms = 2000U, .driver_ctx = &s_ctx[7],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_POTENTIOMETER("s8_pot2", .address_or_pin = 36U,  .min_rate_ms = 200U,  .max_rate_ms = 2000U, .driver_ctx = &s_ctx[8],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_POTENTIOMETER("s9_pot3", .address_or_pin = 39U,  .min_rate_ms = 200U,  .max_rate_ms = 2000U, .driver_ctx = &s_ctx[9],  .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_PIR_HCSR501("s10_pir",  .address_or_pin = 13U,   .required_rate_ms = 500U, .driver_ctx = &s_ctx[10], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_PUSHBUTTON("s11_btn1",  .address_or_pin = 26U,   .required_rate_ms = 100U, .driver_ctx = &s_ctx[11], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_PUSHBUTTON("s12_btn2",  .address_or_pin = 27U,   .required_rate_ms = 100U, .driver_ctx = &s_ctx[12], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_PUSHBUTTON("s13_btn3",  .address_or_pin = 14U,   .required_rate_ms = 100U, .driver_ctx = &s_ctx[13], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_JOYSTICK("s14_joy",     .address_or_pin = 32U,   .echo_or_aux_pin = 33U, .required_rate_ms = 200U, .driver_ctx = &s_ctx[14], .init_fn = s13_init_fn, .read_fn = s13_read_fn),
            USOS_SENSOR_MFRC522("s15_rfid",     .bus_port = 1U, .address_or_pin = 5U, .echo_or_aux_pin = 22U, .required_rate_ms = 500U, .driver_ctx = &s_ctx[15], .init_fn = s13_init_fn, .read_fn = s13_read_fn)
        }
    };
    s_cfg = init_cfg;
    for (uint8_t i = target_count; i < USOS_MAX_SENSORS; ++i) {
        memset(&s_cfg.sensors[i], 0, sizeof(s_cfg.sensors[i]));
    }
    memset(s_ctx, 0, sizeof(s_ctx));
    for (uint8_t i = 0U; i < target_count; ++i) {
        float span = s_cfg.sensors[i].valid_max - s_cfg.sensors[i].valid_min;
        s_ctx[i].type = s_cfg.sensors[i].type;
        s_ctx[i].channel_count = s_cfg.sensors[i].channel_count;
        s_ctx[i].is_bool = (span <= 2.0f && s_cfg.sensors[i].type != USOS_SENSOR_MFRC522);
        s_ctx[i].base_val = s_cfg.sensors[i].valid_min + span * 0.5f;
        s_ctx[i].next_rc = 0;
    }

    init_pipeline(&s_cfg);
    assert(usos_registry_count() == target_count);

    for (uint32_t step = 0U; step < 10U; ++step) {
        uint32_t now_ms = 100U + (step + 1U) * 100U;
        usos_mock_set_time_ms(now_ms);
        for (uint8_t i = 0U; i < target_count; ++i) {
            usos_sensor_entry_t *e = usos_registry_get(i);
            usos_sensor_sample_t sample = {0};
            assert(usos_adapter_read(e->config->id, &sample) == 0);
            assert(sample.channel_count >= 1U);
            assert(sample.channels[0].valid == true);
            drain_obs_queue();
        }
        usos_observation_tick(now_ms);
        usos_adaptive_tick(now_ms);
    }

    const usos_resource_stats_t *res = usos_observation_get_resource();
    assert(res->obs_queue_drops == 0U);
    assert(res->obs_queue_peak <= USOS_OBS_QUEUE_LEN);

    const usos_system_health_t *sys = usos_health_engine_get_system();
    assert(sys->state == USOS_HEALTH_HEALTHY);
    for (uint8_t i = 0U; i < target_count; ++i) {
        assert(s_ctx[i].init_calls == 1);
        assert(s_ctx[i].read_calls >= 1);
        assert(usos_health_engine_get_component(i)->state == USOS_HEALTH_HEALTHY);
    }
}

static void test_fault_isolation_at_16_sensors(void)
{
    run_scale_test(16U);

    /* Inject persistent failure on slot 1 (s1_bmp180) while other 15 stay healthy */
    s_ctx[1].next_rc = -1;

    for (uint32_t step = 10U; step < 260U; ++step) {
        uint32_t now_ms = 100U + (step + 1U) * 100U;
        usos_mock_set_time_ms(now_ms);
        for (uint8_t i = 0U; i < 16U; ++i) {
            usos_sensor_entry_t *e = usos_registry_get(i);
            usos_sensor_sample_t sample;
            (void)usos_adapter_read(e->config->id, &sample);
            drain_obs_queue();
        }
        usos_observation_tick(now_ms);
        usos_recovery_tick(now_ms);
        usos_adaptive_tick(now_ms);
    }

    assert(usos_recovery_get_ctx(1U)->state == USOS_REC_STATE_ISOLATED);

    for (uint8_t i = 0U; i < 16U; ++i) {
        if (i == 1U) {
            continue;
        }
        const usos_sensor_stats_t *st = usos_observation_get_sensor(i);
        assert(st->error_reads == 0U);
        assert(usos_health_engine_get_component(i)->state == USOS_HEALTH_HEALTHY);
    }
    assert(usos_observation_get_resource()->obs_queue_drops == 0U);
}

int main(void)
{
    run_scale_test(4U);
    run_scale_test(8U);
    run_scale_test(12U);
    run_scale_test(16U);
    test_fault_isolation_at_16_sensors();

    printf("test_stage13: ALL PASSED (4/8/12/16 scaling + shared-bus + 16-sensor fault isolation)\n");
    return 0;
}
