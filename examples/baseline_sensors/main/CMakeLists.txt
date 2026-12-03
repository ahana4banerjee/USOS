idf_component_register(
    SRCS
        "main.c"
        "drivers/drivers.c"
        "drivers/dht22/dht22_driver.c"
        "drivers/bmp280/bmp280_driver.c"
        "drivers/hcsr04/hcsr04_driver.c"
        "drivers/ldr/ldr_driver.c"
    INCLUDE_DIRS
        "."
        "drivers"
        "drivers/common"
        "drivers/dht22"
        "drivers/bmp280"
        "drivers/hcsr04"
        "drivers/ldr"
    REQUIRES USOS freertos esp_timer driver esp_adc
)

usos_register_adapter(
    TARGET ${COMPONENT_LIB}
    WRAP_SYMBOLS
        DHT_Read
        BMP280_ReadPressure
        HCSR04_ReadDistance
        LDR_ReadRaw
)
