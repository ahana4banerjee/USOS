cmake_minimum_required(VERSION 3.16)

# External application consuming USOS strictly as a self-contained ESP-IDF component
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(usos_stage14_zero_code_acceptance)
