#include <stddef.h>

static int s_dht_calls = 0;
static int s_bmp_calls = 0;
static int s_dht_rc = 0;
static int s_bmp_rc = 0;

void test8_set_driver_rc(int dht_rc, int bmp_rc)
{
    s_dht_rc = dht_rc;
    s_bmp_rc = bmp_rc;
}

int test8_get_dht_calls(void) { return s_dht_calls; }
int test8_get_bmp_calls(void) { return s_bmp_calls; }

int Mock_DHT_Read(float *out_val)
{
    s_dht_calls++;
    if (s_dht_rc == 0 && out_val != NULL) {
        *out_val = 23.5f;
    }
    return s_dht_rc;
}

int Mock_BMP_Read(float *out_val)
{
    s_bmp_calls++;
    if (s_bmp_rc == 0 && out_val != NULL) {
        *out_val = 1012.4f;
    }
    return s_bmp_rc;
}
