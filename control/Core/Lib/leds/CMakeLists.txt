add_library(leds STATIC src/leds.cpp)

target_include_directories(leds PUBLIC include)

target_link_libraries(leds PUBLIC stm32cubemx common)