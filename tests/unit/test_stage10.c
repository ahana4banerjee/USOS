#include "usos.h"
#include "usos_pal_platform.h"
#include "usos_pal_hw.h"
#include "usos_pal_rtos.h"
#include "usos_pal_telemetry.h"
#include "usos_telemetry.h"
#include "usos_registry.h"
#include "usos_observation.h"
#include "usos_reliability.h"
#include "usos_adaptive.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern void usos_mock_reset(void);
extern void usos_mock_set_time_ms(uint32_t ms);
extern void usos_mock_set_platform_info(const usos_platform_info_t *info);
extern void usos_mock_set_wdt_status(int status);
extern uint32_t usos_mock_hw_reset_count(void);
extern void usos_mock_set_adc_raw(uint8_t unit, uint8_t ch, int raw);
extern void usos_mock_set_tel_connected(bool conn);
extern uint32_t usos_mock_tel_published_count(void);
extern void usos_mock_set_bus_recover_rc(int rc);
extern uint32_t usos_startup_static_ram(void);
uint32_t usos_startup_static_ram(void) { return 1U; }

static void test_1_platform_identity_and_capabilities(void)
{
    usos_mock_reset();
    usos_platform_info_t info;
    assert(usos_pal_platform_get_info(&info) == USOS_PAL_OK);
    assert(info.platform_family == USOS_PLATFORM_HOST_MOCK);
    assert(info.mcu == USOS_MCU_HOST);
    assert(info.board == USOS_BOARD_ID_HOST_SIM);
    assert(info.board_validated == true);
    assert(info.runtime_id_ok == true);
    assert(usos_pal_platform_has_cap(USOS_HW_CAP_GPIO));
    assert(usos_pal_platform_has_cap(USOS_HW_CAP_1WIRE));
    assert(usos_pal_platform_check_cap((uint32_t)(USOS_HW_CAP_I2C | USOS_HW_CAP_SPI)) == USOS_PAL_OK);
    assert(usos_pal_platform_check_cap((uint32_t)USOS_HW_CAP_DAC) == USOS_PAL_ERR_UNSUPPORTED);

    /* Unknown / unspecified board & classic ESP32 ADC2+Wi-Fi restriction */
    usos_platform_info_t esp_info = {
        .platform_family = USOS_PLATFORM_ESP32,
        .mcu = USOS_MCU_ESP32,
        .board = USOS_BOARD_ID_UNKNOWN,
        .capabilities = (uint32_t)(USOS_HW_CAP_GPIO | USOS_HW_CAP_ADC | USOS_HW_CAP_WIFI | USOS_HW_CAP_I2C),
        .board_validated = false,
        .runtime_id_ok = true
    };
    usos_mock_set_platform_info(&esp_info);
    assert(usos_pal_platform_get_info(&info) == USOS_PAL_OK);
    assert(info.board == USOS_BOARD_ID_UNKNOWN);
    assert(info.board_validated == false);
    assert(strcmp(usos_pal_platform_board_str(info.board), "UNKNOWN") == 0);
    assert(strcmp(usos_pal_platform_mcu_str(info.mcu), "ESP32") == 0);

    /* GPIO 6..11 (SPI flash) rejected on ESP32; GPIO 4 accepted */
    assert(usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, 6U) == USOS_PAL_ERR_INVALID);
    assert(usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, 4U) == USOS_PAL_OK);
    /* ADC1 (GPIO 34) allowed, ADC2 (GPIO 12) rejected when Wi-Fi active */
    assert(usos_pal_platform_validate_pin(USOS_BUS_ADC, 0U, 34U) == USOS_PAL_OK);
    assert(usos_pal_platform_validate_pin(USOS_BUS_ADC, 0U, 12U) == USOS_PAL_ERR_UNSUPPORTED);
}

static void test_2_hardware_pal_operations_and_errors(void)
{
    usos_mock_reset();

    /* GPIO */
    assert(usos_pal_gpio_config(4U, USOS_GPIO_MODE_OUTPUT, false, false) == USOS_PAL_OK);
    assert(usos_pal_gpio_write(4U, 1) == USOS_PAL_OK);
    int lvl = 0;
    assert(usos_pal_gpio_read(4U, &lvl) == USOS_PAL_OK && lvl == 1);
    assert(usos_pal_gpio_config(99U, USOS_GPIO_MODE_INPUT, false, false) == USOS_PAL_ERR_INVALID);
    assert(usos_pal_gpio_read(4U, NULL) == USOS_PAL_ERR_INVALID);

    /* ADC */
    usos_mock_set_adc_raw(0U, 6U, 2048);
    assert(usos_pal_adc_init(0U, 6U) == USOS_PAL_OK);
    int raw = 0;
    assert(usos_pal_adc_read_raw(0U, 6U, &raw) == USOS_PAL_OK && raw == 2048);
    assert(usos_pal_adc_init(5U, 0U) == USOS_PAL_ERR_INVALID);

    /* I2C, SPI, UART */
    uint8_t buf[4] = {1, 2, 3, 4};
    assert(usos_pal_i2c_probe(0U, 0x76U) == USOS_PAL_ERR_INVALID); /* not initialized yet */
    assert(usos_pal_i2c_init(0U, 21U, 22U, 100000U) == USOS_PAL_OK);
    assert(usos_pal_i2c_tx(0U, 0x76U, buf, 4U, 50U) == USOS_PAL_OK);
    assert(usos_pal_i2c_rx(0U, 0x76U, buf, 4U, 50U) == USOS_PAL_OK);
    assert(usos_pal_i2c_probe(0U, 0x76U) == USOS_PAL_OK);

    assert(usos_pal_spi_init(1U, 23U, 19U, 18U) == USOS_PAL_OK);
    assert(usos_pal_spi_transfer(1U, 5U, buf, buf, 4U) == USOS_PAL_OK);
    assert(usos_pal_spi_transfer(9U, 5U, buf, buf, 4U) == USOS_PAL_ERR_INVALID);

    assert(usos_pal_uart_init(1U, 17U, 16U, 115200U) == USOS_PAL_OK);
    assert(usos_pal_uart_tx(1U, buf, 4U, 50U) == USOS_PAL_OK);
    assert(usos_pal_uart_rx(1U, buf, 4U, 50U) == USOS_PAL_OK);

    /* 1-Wire */
    bool presence = false;
    uint8_t ow_byte = 0U;
    assert(usos_pal_onewire_reset(15U, &presence) == USOS_PAL_OK && presence == true);
    assert(usos_pal_onewire_write_byte(15U, 0xCCU) == USOS_PAL_OK);
    assert(usos_pal_onewire_read_byte(15U, &ow_byte) == USOS_PAL_OK && ow_byte == 0xAAU);
}

static void test_3_rtos_reset_watchdog_and_bus_recovery(void)
{
    usos_mock_reset();
    assert(usos_pal_rtos_init() == 0);

    usos_pal_mutex_t mtx = USOS_PAL_MUTEX_INVALID;
    assert(usos_pal_mutex_create(&mtx) == 0 && mtx >= 0);
    usos_pal_mutex_lock(mtx);
    usos_pal_mutex_unlock(mtx);

    uint32_t t0 = usos_pal_tick_ms();
    usos_pal_delay_ms(25U);
    assert(usos_pal_tick_ms() == t0 + 25U);

    assert(usos_pal_wdt_init(5000U) == USOS_PAL_OK);
    assert(usos_pal_wdt_feed() == USOS_PAL_OK);
    assert(usos_pal_wdt_status() == USOS_PAL_OK);
    usos_mock_set_wdt_status(USOS_PAL_ERR_TIMEOUT);
    assert(usos_pal_wdt_status() == USOS_PAL_ERR_TIMEOUT);

    assert(usos_pal_hw_reset() == USOS_PAL_OK);
    assert(usos_mock_hw_reset_count() == 1U);

    assert(usos_pal_bus_recover(USOS_BUS_I2C, 0U) == USOS_PAL_OK);
    assert(usos_pal_bus_recover(USOS_BUS_GPIO, 0U) == USOS_PAL_ERR_UNSUPPORTED);
    assert(usos_pal_bus_recover(USOS_BUS_1WIRE, 0U) == USOS_PAL_ERR_UNSUPPORTED);
    assert(usos_pal_task_restart_safe(0U) == USOS_PAL_ERR_UNSUPPORTED);
}

static void test_4_telemetry_pal_and_queue_isolation(void)
{
    usos_mock_reset();
    usos_adapter_config_t cfg = {
        .board = USOS_BOARD_ESP32,
        .device_id = "stage10-pal-tel",
        .sensors = {
            USOS_SENSOR_LDR("ldr_0", .address_or_pin = 34U, .min_rate_ms = 500U, .max_rate_ms = 2000U)
        }
    };
    assert(usos_registry_init(&cfg) == 0);
    usos_observation_init();
    usos_reliability_init();
    usos_adaptive_init(NULL);
    usos_telemetry_init(NULL);

    /* Disconnected transport should not publish, local queue stays bounded */
    usos_mock_set_tel_connected(false);
    usos_telemetry_tick(1000U);
    assert(usos_telemetry_flush_step(4U) == 0U);
    assert(usos_mock_tel_published_count() == 0U);

    /* Connected transport publishes queued events */
    usos_mock_set_tel_connected(true);
    usos_telemetry_tick(4000U);
    uint32_t pub = usos_telemetry_flush_step(8U);
    assert(pub > 0U);
    assert(usos_mock_tel_published_count() == pub);
    assert(usos_pal_tel_get_stack_hwm() == 1024U);
    assert(usos_pal_tel_static_ram_bytes() == 512U);
}

int main(void)
{
    test_1_platform_identity_and_capabilities();
    test_2_hardware_pal_operations_and_errors();
    test_3_rtos_reset_watchdog_and_bus_recovery();
    test_4_telemetry_pal_and_queue_isolation();
    printf("test_stage10: ALL PASSED\n");
    return 0;
}
