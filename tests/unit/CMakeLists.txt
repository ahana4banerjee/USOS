cmake_minimum_required(VERSION 3.16)
project(usos_host_tests C)

enable_testing()

# Build platform-independent USOS core + mock PAL
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../.." "${CMAKE_CURRENT_BINARY_DIR}/usos_core")

add_executable(test_stage2
    test_stage2.c
)
target_link_libraries(test_stage2 PRIVATE usos_core)
target_compile_features(test_stage2 PRIVATE c_std_11)

add_executable(test_stage3
    test_stage3.c
)
target_link_libraries(test_stage3 PRIVATE usos_core)
target_compile_features(test_stage3 PRIVATE c_std_11)

add_executable(test_stage4
    test_stage4.c
)
target_link_libraries(test_stage4 PRIVATE usos_core)
target_compile_features(test_stage4 PRIVATE c_std_11)

add_executable(test_stage5
    test_stage5.c
)
target_link_libraries(test_stage5 PRIVATE usos_core)
target_compile_features(test_stage5 PRIVATE c_std_11)

add_executable(test_stage6
    test_stage6.c
)
target_link_libraries(test_stage6 PRIVATE usos_core)
target_compile_features(test_stage6 PRIVATE c_std_11)

add_executable(test_stage7
    test_stage7.c
)
target_link_libraries(test_stage7 PRIVATE usos_core)
target_compile_features(test_stage7 PRIVATE c_std_11)

add_executable(emit_e2e_telemetry
    emit_e2e_telemetry.c
)
target_link_libraries(emit_e2e_telemetry PRIVATE usos_core)
target_compile_features(emit_e2e_telemetry PRIVATE c_std_11)

add_executable(test_stage8
    test_stage8.c
    test_stage8_drivers.c
)
target_link_libraries(test_stage8 PRIVATE usos_core)
target_compile_features(test_stage8 PRIVATE c_std_11)
# Test Stage 8 CMake wrapper generation, multiple symbols, and duplicate deduplication
usos_register_adapter(
    TARGET test_stage8
    WRAP_SYMBOLS
        Mock_DHT_Read
        Mock_BMP_Read
        Mock_DHT_Read
)

add_test(NAME stage2_unit_tests COMMAND test_stage2)
add_test(NAME stage3_unit_tests COMMAND test_stage3)
add_test(NAME stage4_unit_tests COMMAND test_stage4)
add_test(NAME stage5_unit_tests COMMAND test_stage5)
add_test(NAME stage6_unit_tests COMMAND test_stage6)
add_test(NAME stage7_unit_tests COMMAND test_stage7)
add_test(NAME stage8_unit_tests COMMAND test_stage8)

add_executable(test_stage9
    test_stage9.c
)
target_link_libraries(test_stage9 PRIVATE usos_core)
target_compile_features(test_stage9 PRIVATE c_std_11)
add_test(NAME stage9_unit_tests COMMAND test_stage9)

add_executable(test_stage10
    test_stage10.c
)
target_link_libraries(test_stage10 PRIVATE usos_core)
target_compile_features(test_stage10 PRIVATE c_std_11)
add_test(NAME stage10_unit_tests COMMAND test_stage10)

add_executable(test_stage11
    test_stage11.c
)
target_link_libraries(test_stage11 PRIVATE usos_core)
target_compile_features(test_stage11 PRIVATE c_std_11)
add_test(NAME stage11_unit_tests COMMAND test_stage11)

add_executable(test_stage13
    test_stage13.c
)
target_link_libraries(test_stage13 PRIVATE usos_core)
target_compile_features(test_stage13 PRIVATE c_std_11)
add_test(NAME stage13_unit_tests COMMAND test_stage13)
