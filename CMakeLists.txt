# PortaLoRa: hardware agnostic SX127x LoRa driver.
#
# The core LoRa/LoRa.c and LoRa/LoRa_waveshare.c are platform independent, hardware comes in
# through a lora_port_t. Ready-made ports live next to them, pick one w/ -DLORA_PORT=STM32|NONE:
#   STM32 : LoRa/LoRa_port_stm32.c, HAL SPI + GPIO
#   NONE  : core only, bring your own lora_port_t, any MCU, host tests
# Left empty it is STM32. ESP-IDF always gets the ESP32 port.
#
# ESP-IDF : add this directory to EXTRA_COMPONENT_DIRS, it registers itself as a component
#           named like the folder, so keep it PortaLoRa.
# others  : add_subdirectory() it and link the `portalora` INTERFACE library to the firmware,
#           the sources are compiled w/ the firmware's own include paths.
# STM32 projects can still add the files by hand, there are no platform macros.

# standalone build, ie. host tests. Skipped when a firmware or ESP-IDF pulls this dir in.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.16)
    project(PortaLoRa LANGUAGES C)
endif()

if(NOT CMAKE_BUILD_EARLY_EXPANSION)  # ESP-IDF evaluates this file once in script mode
    set(LORA_PORT "" CACHE STRING "LoRa port: STM32 or NONE, ESP-IDF always gets ESP32 (empty = STM32)")
    set_property(CACHE LORA_PORT PROPERTY STRINGS "" STM32 NONE)
endif()

if(NOT LORA_PORT)
    set(_lora_port STM32)
else()
    string(TOUPPER "${LORA_PORT}" _lora_port)
endif()

if(COMMAND idf_component_register)
    idf_component_register(
        SRCS "LoRa/LoRa.c" "LoRa/LoRa_waveshare.c" "LoRa/LoRa_port_esp32.c"
        INCLUDE_DIRS "LoRa"
        REQUIRES esp_driver_spi
        PRIV_REQUIRES esp_driver_gpio esp_timer freertos)

elseif(_lora_port STREQUAL "STM32" OR _lora_port STREQUAL "NONE")
    add_library(portalora INTERFACE)
    target_sources(portalora INTERFACE
        ${CMAKE_CURRENT_LIST_DIR}/LoRa/LoRa.c
        ${CMAKE_CURRENT_LIST_DIR}/LoRa/LoRa_waveshare.c)
    target_include_directories(portalora INTERFACE ${CMAKE_CURRENT_LIST_DIR}/LoRa)
    if(_lora_port STREQUAL "STM32")
        target_sources(portalora INTERFACE ${CMAKE_CURRENT_LIST_DIR}/LoRa/LoRa_port_stm32.c)
    endif()

else()
    message(FATAL_ERROR "LORA_PORT must be STM32 or NONE outside ESP-IDF, got '${LORA_PORT}'")
endif()

# host tests, standalone only:
#   cmake -S . -B build -DLORA_PORT=NONE -DLORA_BUILD_TESTS=ON
#   cmake --build build && ctest --test-dir build --output-on-failure
option(LORA_BUILD_TESTS "Build the host tests" OFF)

if(LORA_BUILD_TESTS AND NOT COMMAND idf_component_register)
    if(NOT _lora_port STREQUAL "NONE")
        message(FATAL_ERROR "LORA_BUILD_TESTS needs -DLORA_PORT=NONE, the ports need a vendor HAL")
    endif()
    enable_testing()
    add_executable(test_lora ${CMAKE_CURRENT_LIST_DIR}/tests/test_lora.c)
    target_link_libraries(test_lora PRIVATE portalora)
    target_compile_options(test_lora PRIVATE -Wall -Wextra -Wpedantic -Werror)
    set_target_properties(test_lora PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    add_test(NAME lora COMMAND test_lora)
endif()
