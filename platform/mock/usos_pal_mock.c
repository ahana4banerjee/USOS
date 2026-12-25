#include "usos_pal_rtos.h"
#include "usos_pal_hw.h"
#include "usos_pal_platform.h"
#include "usos_pal_telemetry.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t s_mock_ms = 0;
static uint32_t s_mock_us = 0;
static uint32_t s_mock_heap_free = 131072U;
static uint32_t s_mock_heap_min = 110592U;
static uint32_t s_mock_stack_hwm = 2048U;
static uint16_t s_mock_cpu_permille = 120U;
static usos_obs_event_t s_mock_queue[USOS_OBS_QUEUE_LEN];
static uint32_t s_q_head = 0;
static uint32_t s_q_tail = 0;
static uint32_t s_q_count = 0;
static uint32_t s_q_peak_interval = 0;
static int (*s_mock_task_restart_fn)(uint8_t) = NULL;
static int s_mock_bus_recover_rc = 0;
static int s_mock_wdt_status = 0;
static uint32_t s_mock_hw_reset_count = 0U;
static bool s_mock_tel_connected = false;
static uint32_t s_mock_tel_published = 0U;
static uint32_t s_mock_tel_reconnects = 0U;
static uint32_t s_mock_mutex_count = 0U;
static int s_mock_gpio_levels[64];
static bool s_mock_gpio_init[64];
static int s_mock_adc_raw[2][10];
static bool s_mock_i2c_init[2];
static bool s_mock_spi_init[3];
static bool s_mock_uart_init[3];

static usos_platform_info_t s_mock_platform_info = {
    .platform_family = USOS_PLATFORM_HOST_MOCK,
    .mcu = USOS_MCU_HOST,
    .board = USOS_BOARD_ID_HOST_SIM,
    .chip_revision = 1U,
    .cpu_cores = 2U,
    .cpu_freq_mhz = 160U,
    .flash_size_mb = 4U,
    .capabilities = (uint32_t)(USOS_HW_CAP_GPIO | USOS_HW_CAP_ADC |
                               USOS_HW_CAP_I2C | USOS_HW_CAP_SPI |
                               USOS_HW_CAP_UART | USOS_HW_CAP_1WIRE |
                               USOS_HW_CAP_TIMER | USOS_HW_CAP_WDT |
                               USOS_HW_CAP_HW_RESET | USOS_HW_CAP_RUNTIME_STATS |
                               USOS_HW_CAP_HEAP_INFO),
    .board_validated = true,
    .runtime_id_ok = true
};

void usos_mock_reset(void)
{
    s_mock_ms = 0;
    s_mock_us = 0;
    s_mock_heap_free = 131072U;
    s_mock_heap_min = 110592U;
    s_mock_stack_hwm = 2048U;
    s_mock_cpu_permille = 120U;
    s_q_head = 0;
    s_q_tail = 0;
    s_q_count = 0;
    s_q_peak_interval = 0;
    s_mock_task_restart_fn = NULL;
    s_mock_bus_recover_rc = 0;
    s_mock_wdt_status = 0;
    s_mock_hw_reset_count = 0U;
    s_mock_tel_connected = false;
    s_mock_tel_published = 0U;
    s_mock_tel_reconnects = 0U;
    s_mock_mutex_count = 0U;
    memset(s_mock_gpio_levels, 0, sizeof(s_mock_gpio_levels));
    memset(s_mock_gpio_init, 0, sizeof(s_mock_gpio_init));
    memset(s_mock_adc_raw, 0, sizeof(s_mock_adc_raw));
    memset(s_mock_i2c_init, 0, sizeof(s_mock_i2c_init));
    memset(s_mock_spi_init, 0, sizeof(s_mock_spi_init));
    memset(s_mock_uart_init, 0, sizeof(s_mock_uart_init));
    s_mock_platform_info = (usos_platform_info_t){
        .platform_family = USOS_PLATFORM_HOST_MOCK,
        .mcu = USOS_MCU_HOST,
        .board = USOS_BOARD_ID_HOST_SIM,
        .chip_revision = 1U,
        .cpu_cores = 2U,
        .cpu_freq_mhz = 160U,
        .flash_size_mb = 4U,
        .capabilities = (uint32_t)(USOS_HW_CAP_GPIO | USOS_HW_CAP_ADC |
                                   USOS_HW_CAP_I2C | USOS_HW_CAP_SPI |
                                   USOS_HW_CAP_UART | USOS_HW_CAP_1WIRE |
                                   USOS_HW_CAP_TIMER | USOS_HW_CAP_WDT |
                                   USOS_HW_CAP_HW_RESET | USOS_HW_CAP_RUNTIME_STATS |
                                   USOS_HW_CAP_HEAP_INFO),
        .board_validated = true,
        .runtime_id_ok = true
    };
    memset(s_mock_queue, 0, sizeof(s_mock_queue));
}

void usos_mock_set_platform_info(const usos_platform_info_t *info)
{
    if (info != NULL) {
        s_mock_platform_info = *info;
    }
}

void usos_mock_set_wdt_status(int status) { s_mock_wdt_status = status; }
uint32_t usos_mock_hw_reset_count(void) { return s_mock_hw_reset_count; }
void usos_mock_set_adc_raw(uint8_t unit, uint8_t ch, int raw)
{
    if (unit < 2U && ch < 10U) { s_mock_adc_raw[unit][ch] = raw; }
}
void usos_mock_set_tel_connected(bool conn) { s_mock_tel_connected = conn; }
uint32_t usos_mock_tel_published_count(void) { return s_mock_tel_published; }

void usos_mock_set_task_restart_fn(int (*fn)(uint8_t))
{
    s_mock_task_restart_fn = fn;
}

void usos_mock_set_bus_recover_rc(int rc)
{
    s_mock_bus_recover_rc = rc;
}

void usos_mock_set_time_ms(uint32_t ms)
{
    s_mock_ms = ms;
    s_mock_us = ms * 1000U;
}

void usos_mock_set_runtime(uint32_t heap_free, uint32_t heap_min,
                           uint32_t stack_hwm, uint16_t cpu_permille)
{
    s_mock_heap_free = heap_free;
    s_mock_heap_min = heap_min;
    s_mock_stack_hwm = stack_hwm;
    s_mock_cpu_permille = cpu_permille;
}

uint32_t usos_mock_obs_count(void)
{
    return s_q_count;
}

int usos_pal_rtos_init(void)
{
    usos_mock_reset();
    return 0;
}

int usos_pal_task_start(usos_task_fn_t fn, void *arg)
{
    (void)fn;
    (void)arg;
    return 0;
}

bool usos_pal_obs_queue_send(const usos_obs_event_t *event)
{
    if (event == NULL || s_q_count >= USOS_OBS_QUEUE_LEN) {
        return false;
    }
    s_mock_queue[s_q_tail] = *event;
    s_q_tail = (s_q_tail + 1U) % USOS_OBS_QUEUE_LEN;
    s_q_count++;
    if (s_q_count > s_q_peak_interval) {
        s_q_peak_interval = s_q_count;
    }
    return true;
}

bool usos_pal_obs_queue_recv(usos_obs_event_t *out_event, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (out_event == NULL || s_q_count == 0U) {
        return false;
    }
    *out_event = s_mock_queue[s_q_head];
    s_q_head = (s_q_head + 1U) % USOS_OBS_QUEUE_LEN;
    s_q_count--;
    return true;
}

uint32_t usos_pal_tick_ms(void)
{
    return s_mock_ms;
}

uint32_t usos_pal_tick_us(void)
{
    return s_mock_us;
}

uint32_t usos_pal_heap_free(void)
{
    return s_mock_heap_free;
}

uint32_t usos_pal_heap_min(void)
{
    return s_mock_heap_min;
}

uint32_t usos_pal_obs_queue_depth(void)
{
    return s_q_count;
}

uint32_t usos_pal_obs_queue_peak_and_reset(void)
{
    uint32_t peak = s_q_peak_interval;
    s_q_peak_interval = 0U;
    return peak;
}

uint32_t usos_pal_get_own_stack_hwm(void)
{
    return s_mock_stack_hwm;
}

int usos_pal_get_runtime_stats(usos_runtime_stats_t *out_stats)
{
    if (out_stats == NULL) {
        return -1;
    }
    out_stats->task_count = 3U;
    out_stats->tracked_count = 1U;
    out_stats->total_cpu_permille = s_mock_cpu_permille;
    out_stats->free_heap_bytes = s_mock_heap_free;
    out_stats->min_free_heap_bytes = s_mock_heap_min;
    strncpy(out_stats->tasks[0].name, "usos_task", sizeof(out_stats->tasks[0].name) - 1U);
    out_stats->tasks[0].name[sizeof(out_stats->tasks[0].name) - 1U] = '\0';
    out_stats->tasks[0].state = 0U;
    out_stats->tasks[0].stack_hwm_bytes = s_mock_stack_hwm;
    out_stats->tasks[0].cpu_permille = 20U;
    return 0;
}

uint32_t usos_pal_static_ram_bytes(void)
{
    return (uint32_t)sizeof(s_mock_queue);
}

void usos_pal_log(const char *tag, const char *fmt, ...)
{
    va_list args;
    printf("[%s] ", tag != NULL ? tag : "USOS");
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("\n");
}

int usos_pal_bus_recover(usos_bus_type_t bus, uint8_t port)
{
    (void)port;
    if (bus == USOS_BUS_I2C || bus == USOS_BUS_SPI || bus == USOS_BUS_UART) {
        return s_mock_bus_recover_rc;
    }
    return USOS_PAL_ERR_UNSUPPORTED;
}

int usos_pal_gpio_config(uint16_t pin, usos_pal_gpio_mode_t mode, bool pullup, bool pulldown)
{
    (void)mode; (void)pullup; (void)pulldown;
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) { return rc; }
    s_mock_gpio_init[pin] = true;
    return USOS_PAL_OK;
}

int usos_pal_gpio_read(uint16_t pin, int *out_level)
{
    if (out_level == NULL) { return USOS_PAL_ERR_INVALID; }
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) { return rc; }
    *out_level = s_mock_gpio_levels[pin];
    return USOS_PAL_OK;
}

int usos_pal_gpio_write(uint16_t pin, int level)
{
    int rc = usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
    if (rc != USOS_PAL_OK) { return rc; }
    s_mock_gpio_levels[pin] = level ? 1 : 0;
    return USOS_PAL_OK;
}

int usos_pal_gpio_reset(uint16_t pin, uint32_t pulse_ms)
{
    (void)pulse_ms;
    return usos_pal_platform_validate_pin(USOS_BUS_GPIO, 0U, pin);
}

int usos_pal_adc_init(uint8_t unit, uint8_t channel)
{
    int rc = usos_pal_platform_check_cap((uint32_t)USOS_HW_CAP_ADC);
    if (rc != USOS_PAL_OK) { return rc; }
    if (unit >= 2U || channel >= 10U) { return USOS_PAL_ERR_INVALID; }
    return USOS_PAL_OK;
}

int usos_pal_adc_read_raw(uint8_t unit, uint8_t channel, int *out_raw)
{
    if (out_raw == NULL || unit >= 2U || channel >= 10U) { return USOS_PAL_ERR_INVALID; }
    int rc = usos_pal_platform_check_cap((uint32_t)USOS_HW_CAP_ADC);
    if (rc != USOS_PAL_OK) { return rc; }
    *out_raw = s_mock_adc_raw[unit][channel];
    return USOS_PAL_OK;
}

int usos_pal_i2c_init(uint8_t port, uint16_t sda_pin, uint16_t scl_pin, uint32_t freq_hz)
{
    (void)sda_pin; (void)scl_pin; (void)freq_hz;
    if (port >= 2U) { return USOS_PAL_ERR_INVALID; }
    s_mock_i2c_init[port] = true;
    return USOS_PAL_OK;
}

int usos_pal_i2c_tx(uint8_t port, uint8_t addr, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)addr; (void)timeout_ms;
    if (port >= 2U || data == NULL || len == 0U || !s_mock_i2c_init[port]) { return USOS_PAL_ERR_INVALID; }
    return USOS_PAL_OK;
}

int usos_pal_i2c_rx(uint8_t port, uint8_t addr, uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)addr; (void)timeout_ms;
    if (port >= 2U || data == NULL || len == 0U || !s_mock_i2c_init[port]) { return USOS_PAL_ERR_INVALID; }
    memset(data, 0, len);
    return USOS_PAL_OK;
}

int usos_pal_i2c_tx_rx(uint8_t port, uint8_t addr, const uint8_t *tx, size_t tx_len,
                       uint8_t *rx, size_t rx_len, uint32_t timeout_ms)
{
    (void)addr; (void)timeout_ms;
    if (port >= 2U || tx == NULL || tx_len == 0U || rx == NULL || rx_len == 0U || !s_mock_i2c_init[port]) {
        return USOS_PAL_ERR_INVALID;
    }
    memset(rx, 0, rx_len);
    return USOS_PAL_OK;
}

int usos_pal_i2c_probe(uint8_t port, uint8_t addr)
{
    (void)addr;
    if (port >= 2U || !s_mock_i2c_init[port]) { return USOS_PAL_ERR_INVALID; }
    return USOS_PAL_OK;
}

int usos_pal_spi_init(uint8_t host, uint16_t mosi_pin, uint16_t miso_pin, uint16_t sclk_pin)
{
    (void)mosi_pin; (void)miso_pin; (void)sclk_pin;
    if (host >= 3U) { return USOS_PAL_ERR_INVALID; }
    s_mock_spi_init[host] = true;
    return USOS_PAL_OK;
}

int usos_pal_spi_transfer(uint8_t host, uint16_t cs_pin, const uint8_t *tx, uint8_t *rx, size_t len)
{
    (void)cs_pin; (void)tx;
    if (host >= 3U || len == 0U || !s_mock_spi_init[host]) { return USOS_PAL_ERR_INVALID; }
    if (rx != NULL) { memset(rx, 0, len); }
    return USOS_PAL_OK;
}

int usos_pal_uart_init(uint8_t port, uint16_t tx_pin, uint16_t rx_pin, uint32_t baud)
{
    (void)tx_pin; (void)rx_pin;
    if (port >= 3U || baud == 0U) { return USOS_PAL_ERR_INVALID; }
    s_mock_uart_init[port] = true;
    return USOS_PAL_OK;
}

int usos_pal_uart_tx(uint8_t port, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (port >= 3U || data == NULL || len == 0U || !s_mock_uart_init[port]) { return USOS_PAL_ERR_INVALID; }
    return USOS_PAL_OK;
}

int usos_pal_uart_rx(uint8_t port, uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (port >= 3U || data == NULL || len == 0U || !s_mock_uart_init[port]) { return USOS_PAL_ERR_INVALID; }
    memset(data, 0, len);
    return USOS_PAL_OK;
}

int usos_pal_onewire_reset(uint16_t pin, bool *out_presence)
{
    if (out_presence == NULL) { return USOS_PAL_ERR_INVALID; }
    int rc = usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, pin);
    if (rc != USOS_PAL_OK) { return rc; }
    *out_presence = true;
    return USOS_PAL_OK;
}

int usos_pal_onewire_write_byte(uint16_t pin, uint8_t byte)
{
    (void)byte;
    return usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, pin);
}

int usos_pal_onewire_read_byte(uint16_t pin, uint8_t *out_byte)
{
    if (out_byte == NULL) { return USOS_PAL_ERR_INVALID; }
    int rc = usos_pal_platform_validate_pin(USOS_BUS_1WIRE, 0U, pin);
    if (rc != USOS_PAL_OK) { return rc; }
    *out_byte = 0xAAU;
    return USOS_PAL_OK;
}

void usos_pal_delay_us(uint32_t us) { s_mock_us += us; }
void usos_pal_delay_ms(uint32_t ms) { s_mock_ms += ms; s_mock_us += ms * 1000U; }

int usos_pal_mutex_create(usos_pal_mutex_t *out_mutex)
{
    if (out_mutex == NULL || s_mock_mutex_count >= 8U) { return -1; }
    *out_mutex = (usos_pal_mutex_t)s_mock_mutex_count++;
    return 0;
}
void usos_pal_mutex_lock(usos_pal_mutex_t mutex) { (void)mutex; }
void usos_pal_mutex_unlock(usos_pal_mutex_t mutex) { (void)mutex; }

int usos_pal_wdt_init(uint32_t timeout_ms)
{
    return (timeout_ms > 0U) ? USOS_PAL_OK : USOS_PAL_ERR_INVALID;
}
int usos_pal_wdt_feed(void) { return s_mock_wdt_status; }
int usos_pal_wdt_status(void) { return s_mock_wdt_status; }
int usos_pal_hw_reset(void) { s_mock_hw_reset_count++; return USOS_PAL_OK; }

int usos_pal_platform_get_info(usos_platform_info_t *out_info)
{
    if (out_info == NULL) { return USOS_PAL_ERR_INVALID; }
    *out_info = s_mock_platform_info;
    return USOS_PAL_OK;
}

int usos_pal_tel_task_start(usos_task_fn_t fn, void *arg, uint32_t stack_bytes, uint32_t prio)
{
    (void)fn; (void)arg; (void)stack_bytes; (void)prio;
    return 0;
}
uint32_t usos_pal_tel_get_stack_hwm(void) { return 1024U; }
uint32_t usos_pal_tel_static_ram_bytes(void) { return 512U; }
void usos_pal_tel_transport_start(void) {}
bool usos_pal_tel_transport_is_connected(void) { return s_mock_tel_connected; }
int usos_pal_tel_transport_publish(const char *topic, const char *payload, size_t len,
                                   int qos, bool retain, void *ctx)
{
    (void)topic; (void)payload; (void)len; (void)qos; (void)retain; (void)ctx;
    if (!s_mock_tel_connected) { return -1; }
    s_mock_tel_published++;
    return 0;
}
uint32_t usos_pal_tel_transport_reconnect_count(void) { return s_mock_tel_reconnects; }

int usos_pal_task_restart_safe(uint8_t sensor_index)
{
    if (s_mock_task_restart_fn != NULL) {
        return s_mock_task_restart_fn(sensor_index);
    }
    return USOS_PAL_ERR_UNSUPPORTED;
}
