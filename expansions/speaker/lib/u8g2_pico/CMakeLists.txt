add_library(u8g2_pico STATIC src/u8g2_pico_hal.c)

target_include_directories(u8g2_pico PUBLIC include)

target_link_libraries(u8g2_pico PUBLIC
    pico_stdlib
    hardware_i2c
    u8g2
)