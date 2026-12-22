# Header-only protocol library shared by the board firmware projects.
#
# An INTERFACE target has no compiled sources; it only propagates usage
# requirements (include dirs, compile features, ...) to its consumers.
add_library(protocols INTERFACE)

# Public headers live at the root of this directory.
target_include_directories(protocols INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_sources(protocols PRIVATE
    ../types.hpp
)

# Headers are dual C/C++ compatible (<stdint.h>, <stddef.h>). CMake applies
# c_std_* only to C consumers and cxx_std_* only to C++ consumers, so a
# single INTERFACE target covers both languages.
target_compile_features(protocols INTERFACE
    c_std_99
    cxx_std_11
)

# List headers so they show up in IDEs (clangd, etc.) and are picked up
# on install/export later. Not required for building.
target_sources(protocols INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/crc32.h
    ${CMAKE_CURRENT_SOURCE_DIR}/uart_power.h
    ${CMAKE_CURRENT_SOURCE_DIR}/i2c_kicker.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/spi_motors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/i2c_speaker.h
)
