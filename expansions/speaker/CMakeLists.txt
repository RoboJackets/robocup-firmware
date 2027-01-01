# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.18)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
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
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

set(FREERTOS_KERNEL_PATH ${CMAKE_CURRENT_LIST_DIR}/lib/FreeRTOS-Kernel)
include(FreeRTOS_Kernel_import.cmake)

project(speaker C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()


add_subdirectory(lib/u8g2_pico)
add_subdirectory(lib/no_os_fatfs/src fatfs_build)
add_subdirectory(lib/i2s_audio)
add_subdirectory(lib/eyes)

# Add executable. Default name is the project name, version 0.1

add_executable(speaker 
        src/speaker.cpp
        src/hw_config.c)

pico_set_program_name(speaker "speaker")
pico_set_program_version(speaker "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(speaker 0)
pico_enable_stdio_usb(speaker 1)

add_subdirectory(
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common
    ${CMAKE_CURRENT_BINARY_DIR}/common
)

target_include_directories(FreeRTOS-Kernel INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)

# Add the standard library to the build
target_link_libraries(speaker
        pico_stdlib
        pico_i2c_slave
        hardware_i2c
        hardware_irq
        FreeRTOS-Kernel
        FreeRTOS-Kernel-Heap4
        u8g2_pico
        no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
        i2s_audio
        eyes
        common
)

target_compile_definitions(speaker PRIVATE PICO_STACK_SIZE=0x1000)

# Add the standard include files to the build
target_include_directories(speaker PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src
)

pico_add_extra_outputs(speaker)
