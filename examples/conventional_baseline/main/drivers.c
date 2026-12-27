#include "drivers.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include <math.h>
#include <string.h>

/* Shared handles managed manually by application */
static i2c_master_bus_handle_t s_i2c_bus = NULL;
static i2c_master_dev_handle_t s_bmp180_dev = NULL;
static i2c_master_dev_handle_t s_mpu6050_dev = NULL;
static adc_oneshot_unit_handle_t s_adc1 = NULL;
static spi_device_handle_t s_rfid_spi = NULL;

/* BMP180 calibration */
static struct {
    int16_t ac1, ac2, ac3, b1, b2, mb, mc, md;
    uint16_t ac4, ac5, ac6;
} s_bmp_cal;
static bool s_bmp_ok = false;
static bool s_mpu_ok = false;
static bool s_rfid_ok = false;

static int i2c_reg_read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *buf, size_t len)
{
    if (dev == NULL) return -1;
    return (i2c_master_transmit_receive(dev, &reg, 1, buf, len, 50) == ESP_OK) ? 0 : -1;
}

static int i2c_reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val)
{
    if (dev == NULL) return -1;
    uint8_t pkt[2] = { reg, val };
    return (i2c_master_transmit(dev, pkt, 2, 50) == ESP_OK) ? 0 : -1;
}

static int16_t s16_be(const uint8_t *b) { return (int16_t)(((uint16_t)b[0] << 8) | b[1]); }
static uint16_t u16_be(const uint8_t *b) { return (uint16_t)(((uint16_t)b[0] << 8) | b[1]); }

static uint8_t mfrc_read_reg(uint8_t reg)
{
    if (s_rfid_spi == NULL) return 0;
    uint8_t tx[2] = { (uint8_t)(((reg << 1) & 0x7EU) | 0x80U), 0x00U };
    uint8_t rx[2] = { 0 };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx, .rx_buffer = rx };
    return (spi_device_transmit(s_rfid_spi, &t) == ESP_OK) ? rx[1] : 0;
}

static void mfrc_write_reg(uint8_t reg, uint8_t val)
{
    if (s_rfid_spi == NULL) return;
    uint8_t tx[2] = { (uint8_t)((reg << 1) & 0x7EU), val };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx };
    (void)spi_device_transmit(s_rfid_spi, &t);
}

int conv_drivers_init_all(void)
{
    /* 1. Shared I2C0 Bus (BMP180 @ 0x77 + MPU6050 @ 0x68) */
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_21,
        .scl_io_num = GPIO_NUM_22,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };
    if (i2c_new_master_bus(&bus_cfg, &s_i2c_bus) == ESP_OK) {
        i2c_device_config_t bmp_cfg = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x77, .scl_speed_hz = 100000 };
        if (i2c_master_bus_add_device(s_i2c_bus, &bmp_cfg, &s_bmp180_dev) == ESP_OK) {
            uint8_t cal[22] = { 0 };
            if (i2c_reg_read(s_bmp180_dev, 0xAA, cal, 22) == 0) {
                s_bmp_cal.ac1 = s16_be(&cal[0]);  s_bmp_cal.ac2 = s16_be(&cal[2]);
                s_bmp_cal.ac3 = s16_be(&cal[4]);  s_bmp_cal.ac4 = u16_be(&cal[6]);
                s_bmp_cal.ac5 = u16_be(&cal[8]);  s_bmp_cal.ac6 = u16_be(&cal[10]);
                s_bmp_cal.b1  = s16_be(&cal[12]); s_bmp_cal.b2  = s16_be(&cal[14]);
                s_bmp_cal.mb  = s16_be(&cal[16]); s_bmp_cal.mc  = s16_be(&cal[18]);
                s_bmp_cal.md  = s16_be(&cal[20]);
                s_bmp_ok = true;
            }
        }
        i2c_device_config_t mpu_cfg = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x68, .scl_speed_hz = 100000 };
        if (i2c_master_bus_add_device(s_i2c_bus, &mpu_cfg, &s_mpu6050_dev) == ESP_OK) {
            if (i2c_reg_write(s_mpu6050_dev, 0x6B, 0x00) == 0) {
                s_mpu_ok = true;
            }
        }
    }

    /* 2. Shared ADC1 Unit (CH0=36, CH3=39, CH4=32, CH5=33, CH6=34, CH7=35) */
    adc_oneshot_unit_init_cfg_t ucfg = { .unit_id = ADC_UNIT_1, .ulp_mode = ADC_ULP_MODE_DISABLE };
    if (adc_oneshot_new_unit(&ucfg, &s_adc1) == ESP_OK) {
        adc_oneshot_chan_cfg_t ccfg = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
        adc_channel_t chs[6] = { ADC_CHANNEL_0, ADC_CHANNEL_3, ADC_CHANNEL_4, ADC_CHANNEL_5, ADC_CHANNEL_6, ADC_CHANNEL_7 };
        for (int i = 0; i < 6; ++i) {
            (void)adc_oneshot_config_channel(s_adc1, chs[i], &ccfg);
        }
    }

    /* 3. GPIO Sensors (DHT22=4, HCSR04=16/17, PIR=13, Joystick SEL=25, Button=26) */
    gpio_set_direction(GPIO_NUM_4, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode(GPIO_NUM_4, GPIO_PULLUP_ONLY);
    gpio_set_level(GPIO_NUM_4, 1);

    gpio_set_direction(GPIO_NUM_16, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_NUM_16, 0);
    gpio_set_direction(GPIO_NUM_17, GPIO_MODE_INPUT);

    gpio_set_direction(GPIO_NUM_13, GPIO_MODE_INPUT);

    gpio_set_direction(GPIO_NUM_25, GPIO_MODE_INPUT);
    gpio_set_pull_mode(GPIO_NUM_25, GPIO_PULLUP_ONLY);

    gpio_set_direction(GPIO_NUM_26, GPIO_MODE_INPUT);
    gpio_set_pull_mode(GPIO_NUM_26, GPIO_PULLUP_ONLY);

    /* 4. SPI2 MFRC522 (CS=5, SCK=18, MISO=19, MOSI=23, RST=14) */
    gpio_set_direction(GPIO_NUM_14, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_NUM_14, 1);
    spi_bus_config_t spi_bus = {
        .mosi_io_num = 23, .miso_io_num = 19, .sclk_io_num = 18,
        .quadwp_io_num = -1, .quadhd_io_num = -1
    };
    if (spi_bus_initialize(SPI2_HOST, &spi_bus, SPI_DMA_CH_AUTO) == ESP_OK) {
        spi_device_interface_config_t dev_cfg = { .clock_speed_hz = 1000000, .mode = 0, .spics_io_num = 5, .queue_size = 2 };
        if (spi_bus_add_device(SPI2_HOST, &dev_cfg, &s_rfid_spi) == ESP_OK) {
            mfrc_write_reg(0x01, 0x0F); /* SoftReset */
            esp_rom_delay_us(5000);
            mfrc_write_reg(0x2A, 0x8D);
            mfrc_write_reg(0x2B, 0x3E);
            mfrc_write_reg(0x2D, 30);
            mfrc_write_reg(0x2C, 0);
            mfrc_write_reg(0x15, 0x40);
            mfrc_write_reg(0x11, 0x3D);
            mfrc_write_reg(0x14, mfrc_read_reg(0x14) | 0x03);
            s_rfid_ok = (mfrc_read_reg(0x37) != 0x00);
        }
    }
    return 0;
}

static int dht_wait_level(int level, int timeout_us)
{
    int64_t t0 = esp_timer_get_time();
    while (gpio_get_level(GPIO_NUM_4) != level) {
        if ((esp_timer_get_time() - t0) > timeout_us) return -1;
    }
    return (int)(esp_timer_get_time() - t0);
}

int conv_dht22_read(float *temp_c, float *hum_pct)
{
    uint8_t d[5] = { 0 };
    gpio_set_direction(GPIO_NUM_4, GPIO_MODE_OUTPUT_OD);
    gpio_set_level(GPIO_NUM_4, 0);
    esp_rom_delay_us(1200);
    gpio_set_level(GPIO_NUM_4, 1);
    esp_rom_delay_us(30);
    gpio_set_direction(GPIO_NUM_4, GPIO_MODE_INPUT);
    gpio_set_pull_mode(GPIO_NUM_4, GPIO_PULLUP_ONLY);

    if (dht_wait_level(0, 100) < 0 || dht_wait_level(1, 100) < 0 || dht_wait_level(0, 100) < 0) return -1;
    for (int i = 0; i < 40; ++i) {
        if (dht_wait_level(1, 80) < 0) return -1;
        int high_us = dht_wait_level(0, 100);
        if (high_us < 0) return -1;
        d[i / 8] <<= 1;
        if (high_us > 40) d[i / 8] |= 1;
    }
    if (((d[0] + d[1] + d[2] + d[3]) & 0xFF) != d[4]) return -1;
    uint16_t rh = ((uint16_t)d[0] << 8) | d[1];
    uint16_t rt = (((uint16_t)(d[2] & 0x7F)) << 8) | d[3];
    *hum_pct = rh * 0.1f;
    *temp_c = ((d[2] & 0x80) ? -1.0f : 1.0f) * (rt * 0.1f);
    return 0;
}

int conv_bmp180_read(float *press_hpa, float *temp_c)
{
    if (!s_bmp_ok) return -1;
    uint8_t buf[3] = { 0 };
    if (i2c_reg_write(s_bmp180_dev, 0xF4, 0x2E) != 0) return -1;
    esp_rom_delay_us(5000);
    if (i2c_reg_read(s_bmp180_dev, 0xF6, buf, 2) != 0) return -1;
    int32_t ut = ((int32_t)buf[0] << 8) | buf[1];
    if (i2c_reg_write(s_bmp180_dev, 0xF4, 0x34) != 0) return -1;
    esp_rom_delay_us(5000);
    if (i2c_reg_read(s_bmp180_dev, 0xF6, buf, 3) != 0) return -1;
    int32_t up = (((int32_t)buf[0] << 16) | ((int32_t)buf[1] << 8) | buf[2]) >> 8;

    int32_t x1 = ((ut - (int32_t)s_bmp_cal.ac6) * (int32_t)s_bmp_cal.ac5) >> 15;
    int32_t denom = x1 + s_bmp_cal.md;
    if (denom == 0) return -1;
    int32_t x2 = ((int32_t)s_bmp_cal.mc << 11) / denom;
    int32_t b5 = x1 + x2;
    *temp_c = ((b5 + 8) >> 4) * 0.1f;

    int32_t b6 = b5 - 4000;
    x1 = (s_bmp_cal.b2 * ((b6 * b6) >> 12)) >> 11;
    x2 = (s_bmp_cal.ac2 * b6) >> 11;
    int32_t x3 = x1 + x2;
    int32_t b3 = (((((int32_t)s_bmp_cal.ac1) * 4 + x3)) + 2) / 4;
    x1 = (s_bmp_cal.ac3 * b6) >> 13;
    x2 = (s_bmp_cal.b1 * ((b6 * b6) >> 12)) >> 16;
    x3 = ((x1 + x2) + 2) >> 2;
    uint32_t b4 = ((uint32_t)s_bmp_cal.ac4 * (uint32_t)(x3 + 32768)) >> 15;
    if (b4 == 0) return -1;
    uint32_t b7 = ((uint32_t)(up - b3) * 50000U);
    int32_t p = (b7 < 0x80000000U) ? (int32_t)((b7 * 2U) / b4) : (int32_t)((b7 / b4) * 2U);
    x1 = (p >> 8) * (p >> 8);
    x1 = (x1 * 3038) >> 16;
    x2 = (-7357 * p) >> 16;
    p = p + ((x1 + x2 + 3791) >> 4);
    *press_hpa = (float)p / 100.0f;
    return 0;
}

int conv_mpu6050_read(float *ax, float *ay, float *az, float *gx, float *gy, float *gz, float *temp_c)
{
    if (!s_mpu_ok) return -1;
    uint8_t b[14] = { 0 };
    if (i2c_reg_read(s_mpu6050_dev, 0x3B, b, 14) != 0) return -1;
    *ax = (float)s16_be(&b[0]) * (9.80665f / 16384.0f);
    *ay = (float)s16_be(&b[2]) * (9.80665f / 16384.0f);
    *az = (float)s16_be(&b[4]) * (9.80665f / 16384.0f);
    *temp_c = (float)s16_be(&b[6]) / 340.0f + 36.53f;
    *gx = (float)s16_be(&b[8]) / 131.0f;
    *gy = (float)s16_be(&b[10]) / 131.0f;
    *gz = (float)s16_be(&b[12]) / 131.0f;
    return 0;
}

int conv_hcsr04_read(float *dist_cm)
{
    gpio_set_level(GPIO_NUM_16, 0);
    esp_rom_delay_us(2);
    gpio_set_level(GPIO_NUM_16, 1);
    esp_rom_delay_us(10);
    gpio_set_level(GPIO_NUM_16, 0);

    int64_t t0 = esp_timer_get_time();
    while (gpio_get_level(GPIO_NUM_17) == 0) {
        if ((esp_timer_get_time() - t0) > 25000) return -1;
    }
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(GPIO_NUM_17) == 1) {
        if ((esp_timer_get_time() - start) > 30000) return -1;
    }
    *dist_cm = (float)(esp_timer_get_time() - start) * 0.0343f * 0.5f;
    return 0;
}

int conv_pir_read(bool *motion) { *motion = (gpio_get_level(GPIO_NUM_13) != 0); return 0; }

int conv_ldr_read(float *adc_raw)
{
    int r = 0;
    if (s_adc1 == NULL || adc_oneshot_read(s_adc1, ADC_CHANNEL_6, &r) != ESP_OK) return -1;
    *adc_raw = (float)r;
    return 0;
}

int conv_ntc_read(float *temp_c)
{
    int r = 0;
    if (s_adc1 == NULL || adc_oneshot_read(s_adc1, ADC_CHANNEL_7, &r) != ESP_OK) return -1;
    if (r <= 0 || r >= 4095) return -1;
    float r_ntc = 10000.0f / (4095.0f / (float)r - 1.0f);
    float inv_t = (1.0f / 298.15f) + (logf(r_ntc / 10000.0f) / 3950.0f);
    *temp_c = (1.0f / inv_t) - 273.15f;
    return 0;
}

int conv_mq2_read(int32_t *adc_raw, float *volts)
{
    int r = 0;
    if (s_adc1 == NULL || adc_oneshot_read(s_adc1, ADC_CHANNEL_5, &r) != ESP_OK) return -1;
    *adc_raw = r;
    *volts = ((float)r * 3.3f) / 4095.0f;
    return 0;
}

int conv_pot_read(int32_t *adc_raw, float *pct)
{
    int r = 0;
    if (s_adc1 == NULL || adc_oneshot_read(s_adc1, ADC_CHANNEL_4, &r) != ESP_OK) return -1;
    *adc_raw = r;
    *pct = ((float)r * 100.0f) / 4095.0f;
    return 0;
}

int conv_joystick_read(int32_t *x, int32_t *y, bool *btn)
{
    int rx = 0, ry = 0;
    if (s_adc1 == NULL || adc_oneshot_read(s_adc1, ADC_CHANNEL_0, &rx) != ESP_OK ||
        adc_oneshot_read(s_adc1, ADC_CHANNEL_3, &ry) != ESP_OK) return -1;
    *x = rx; *y = ry; *btn = (gpio_get_level(GPIO_NUM_25) == 0);
    return 0;
}

int conv_mfrc522_read(bool *card_present, int32_t *uid)
{
    *card_present = false;
    *uid = 0;
    if (!s_rfid_ok) return -1;
    /* REQA (0x26) via FIFO */
    mfrc_write_reg(0x01, 0x00);
    mfrc_write_reg(0x04, 0x7F);
    mfrc_write_reg(0x0A, 0x80);
    mfrc_write_reg(0x09, 0x26);
    mfrc_write_reg(0x0D, 0x07);
    mfrc_write_reg(0x01, 0x0C);
    mfrc_write_reg(0x0D, 0x87);
    esp_rom_delay_us(2000);
    uint8_t irq = mfrc_read_reg(0x04);
    if ((irq & 0x30U) != 0U && mfrc_read_reg(0x0A) >= 2U) {
        *card_present = true;
        *uid = 0xDEADBEEF;
    }
    return 0;
}

int conv_pushbutton_read(bool *pressed) { *pressed = (gpio_get_level(GPIO_NUM_26) == 0); return 0; }
