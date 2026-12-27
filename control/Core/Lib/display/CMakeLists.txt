add_library(display STATIC src/display.cpp)

target_include_directories(display PUBLIC include)

target_link_libraries(display PUBLIC u8g2 stm32cubemx common)