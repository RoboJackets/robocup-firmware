# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(PICO_BOARD power_board CACHE STRING "Board type")
set(PICO_PLATFORM rp2350 CACHE STRING "Platform")   # if not set by header

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(power-board C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Shared header-only protocol library (sibling directory)
add_subdirectory(
    ${CMAKE_CURRENT_LIST_DIR}/../common_protocol
    ${CMAKE_CURRENT_BINARY_DIR}/common_protocol
)

# Add executable. Default name is the project name, version 0.1

add_executable(power-board 
src/main.cpp
src/hardware.cpp
src/core0_main.cpp
src/core1_main.cpp


src/drivers/battery.cpp
src/drivers/ina226.cpp
src/drivers/lm75.cpp
src/drivers/rails.cpp
src/drivers/estop.cpp
src/drivers/flashconfig.cpp
)

pico_set_program_name(power-board "power-board")
pico_set_program_version(power-board "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(power-board 0)
pico_enable_stdio_usb(power-board 1)

# Add the standard library to the build
target_link_libraries(power-board
        pico_stdlib
        pico_multicore
        pico_sync
        pico_flash
        hardware_gpio
        hardware_adc
        hardware_i2c
        hardware_uart
        hardware_pwm
        hardware_flash
        hardware_watchdog
        common_protocol
        )

# Add the standard include files to the build
target_include_directories(power-board PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/src
)

pico_add_extra_outputs(power-board)

