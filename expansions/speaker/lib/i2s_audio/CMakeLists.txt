add_library(i2s_audio STATIC
    src/i2s_audio.cpp
)

target_include_directories(i2s_audio PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}/include
)

pico_generate_pio_header(i2s_audio
    ${CMAKE_CURRENT_LIST_DIR}/src/audio_i2s.pio
)

target_link_libraries(i2s_audio PUBLIC
    pico_stdlib
    hardware_pio
    hardware_dma
    hardware_clocks
    hardware_irq
    no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
)