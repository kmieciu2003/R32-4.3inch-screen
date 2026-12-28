cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
set(SUPPORTED_TARGETS esp32s3)

# Źródło danych: sim - symulacja na biurko (napis SYM), car - auto przez CAN.
set(R32_SOURCE "" CACHE STRING "sim albo car")
if(NOT R32_SOURCE MATCHES "^(sim|car)$")
    message(FATAL_ERROR "Podaj źródło danych: idf.py -D R32_SOURCE=sim albo car (najprościej tools/build.sh)")
endif()

project(r32_screen)
