add_library(eyes STATIC
    src/eyes.cpp
)

target_include_directories(eyes PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}/include
)

target_link_libraries(eyes PUBLIC
    pico_stdlib
    no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
)