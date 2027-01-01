file(GLOB U8G2_SOURCES ${CMAKE_CURRENT_LIST_DIR}/../u8g2/csrc/*.c)

add_library(u8g2_pico STATIC
    ${U8G2_SOURCES}
    src/u8g2_pico_hal.c
)

target_include_directories(u8g2_pico PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}/../u8g2/csrc
    ${CMAKE_CURRENT_LIST_DIR}/include
)

target_link_libraries(u8g2_pico PUBLIC
    pico_stdlib
    hardware_i2c
)