#include "drivers.h"
#include "dht22_driver.h"
#include "bmp280_driver.h"
#include "hcsr04_driver.h"
#include "ldr_driver.h"
#include <stddef.h>

int DHT_Read(float *temperature)
{
    return dht22_driver_read(temperature, NULL);
}

int DHT_ReadAll(float *temperature, float *humidity)
{
    return dht22_driver_read(temperature, humidity);
}

float DHT_GetLastHumidity(void)
{
    return dht22_driver_last_humidity();
}

int DHT_Reinit(void)
{
    return dht22_driver_reinit();
}

int BMP280_ReadPressure(float *pressure_hpa)
{
    return bmp280_driver_read(pressure_hpa, NULL);
}

int BMP280_ReadAll(float *pressure_hpa, float *temperature)
{
    return bmp280_driver_read(pressure_hpa, temperature);
}

int BMP280_Reinit(void)
{
    return bmp280_driver_reinit();
}

int HCSR04_ReadDistance(float *distance_cm)
{
    return hcsr04_driver_read(distance_cm);
}

int HCSR04_Reinit(void)
{
    return hcsr04_driver_reinit();
}

int LDR_ReadRaw(float *adc_raw)
{
    return ldr_driver_read_raw(adc_raw, NULL);
}

int LDR_ReadVoltage(float *volts)
{
    float raw = 0.0f;
    return ldr_driver_read_raw(&raw, volts);
}

int LDR_Reinit(void)
{
    return ldr_driver_reinit();
}
