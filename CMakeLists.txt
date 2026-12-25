cmake_minimum_required(VERSION 3.16)

if(DEFINED ESP_PLATFORM AND ESP_PLATFORM)
    idf_component_register(
        SRCS
            "src/integration/usos_startup.c"
            "src/integration/usos_wrappers.c"
            "src/registry/usos_registry.c"
            "src/observation/usos_observation.c"
            "src/observation/usos_sensor_monitor.c"
            "src/observation/usos_hw_monitor.c"
            "src/observation/usos_runtime_monitor.c"
            "src/observation/usos_resource_monitor.c"
            "src/reliability/usos_fault_history.c"
            "src/reliability/usos_health_engine.c"
            "src/reliability/usos_fault_detector.c"
            "src/reliability/usos_reliability.c"
            "src/recovery/usos_recovery.c"
            "src/recovery/usos_recovery_policy.c"
            "src/recovery/usos_recovery_verify.c"
            "src/adaptive/usos_adaptive_engine.c"
            "src/adaptive/usos_adaptive_policy.c"
            "src/telemetry/usos_telemetry.c"
            "src/telemetry/usos_telemetry_queue.c"
            "src/telemetry/usos_telemetry_serializer.c"
            "src/telemetry/usos_mqtt_client.c"
            "platform/common/usos_pal_common.c"
            "platform/esp32/identity/usos_pal_identity_esp32.c"
            "platform/esp32/rtos/usos_pal_rtos_esp32.c"
            "platform/esp32/gpio/usos_pal_gpio_esp32.c"
            "platform/esp32/adc/usos_pal_adc_esp32.c"
            "platform/esp32/i2c/usos_pal_i2c_esp32.c"
            "platform/esp32/spi/usos_pal_spi_esp32.c"
            "platform/esp32/uart/usos_pal_uart_esp32.c"
            "platform/esp32/onewire/usos_pal_onewire_esp32.c"
            "platform/esp32/reset/usos_pal_reset_wdt_esp32.c"
            "platform/esp32/telemetry/usos_pal_telemetry_esp32.c"
            "drivers/adapters/usos_builtin_adapters.c"
            "drivers/esp32/environmental/dht22_driver.c"
            "drivers/esp32/environmental/bmp280_driver.c"
            "drivers/esp32/environmental/ds18b20_driver.c"
            "drivers/esp32/environmental/bmp180_driver.c"
            "drivers/esp32/environmental/ntc_driver.c"
            "drivers/esp32/motion/mpu6050_driver.c"
            "drivers/esp32/distance/hcsr04_driver.c"
            "drivers/esp32/distance/pir_hcsr501_driver.c"
            "drivers/esp32/optical/ldr_driver.c"
            "drivers/esp32/gas/mq2_driver.c"
            "drivers/esp32/load/hx711_driver.c"
            "drivers/esp32/identification/mfrc522_driver.c"
            "drivers/esp32/general_io/potentiometer_driver.c"
            "drivers/esp32/general_io/joystick_driver.c"
            "drivers/esp32/general_io/pushbutton_driver.c"
        INCLUDE_DIRS
            "include"
            "drivers/interfaces"
            "drivers/adapters"
            "drivers/esp32/environmental"
            "drivers/esp32/motion"
            "drivers/esp32/distance"
            "drivers/esp32/optical"
            "drivers/esp32/gas"
            "drivers/esp32/load"
            "drivers/esp32/identification"
            "drivers/esp32/general_io"
        PRIV_INCLUDE_DIRS
            "src/telemetry"
        REQUIRES
            freertos
            esp_timer
            driver
            esp_adc
        PRIV_REQUIRES
            mqtt
            esp_wifi
            esp_netif
            nvs_flash
            esp_event
            spi_flash
    )

    # Always wrap app_main so USOS initializes deterministically before user code
    # without requiring an explicit USOS_Init() call.
    idf_build_set_property(LINK_OPTIONS "-Wl,--wrap=app_main" APPEND)
else()
    # Host build (for Unity unit testing without ESP-IDF/FreeRTOS)
    project(usos_core C)
    add_library(usos_core STATIC
        src/registry/usos_registry.c
        src/integration/usos_wrappers.c
        src/observation/usos_observation.c
        src/observation/usos_sensor_monitor.c
        src/observation/usos_hw_monitor.c
        src/observation/usos_runtime_monitor.c
        src/observation/usos_resource_monitor.c
        src/reliability/usos_fault_history.c
        src/reliability/usos_health_engine.c
        src/reliability/usos_fault_detector.c
        src/reliability/usos_reliability.c
        src/recovery/usos_recovery.c
        src/recovery/usos_recovery_policy.c
        src/recovery/usos_recovery_verify.c
        src/adaptive/usos_adaptive_engine.c
        src/adaptive/usos_adaptive_policy.c
        src/telemetry/usos_telemetry.c
        src/telemetry/usos_telemetry_queue.c
        src/telemetry/usos_telemetry_serializer.c
        src/telemetry/usos_mqtt_client.c
        platform/common/usos_pal_common.c
        platform/mock/usos_pal_mock.c
    )
    target_include_directories(usos_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_compile_features(usos_core PUBLIC c_std_11)
    target_compile_definitions(usos_core PUBLIC USOS_HOST_BUILD=1 USOS_CMAKE_ADAPTER_REGISTERED=1)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/usos_cmake_helpers.cmake")
