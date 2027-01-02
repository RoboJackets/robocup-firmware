# Header-only library shared by the board firmware projects.
add_library(common INTERFACE)

target_include_directories(common INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols
)

target_compile_features(common INTERFACE
    c_std_99
    cxx_std_11
)

# Listed for IDE visibility
target_sources(common INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/types.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/crc32.h
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/uart_power.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/power_parser.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/i2c_kicker.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/spi_motors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/i2c_speaker.h
)

target_sources(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/types.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/power_parser.cpp
)