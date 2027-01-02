add_library(power STATIC src/power.cpp)

target_include_directories(power PUBLIC include)

target_link_libraries(power PUBLIC stm32cubemx common)

target_compile_options(power PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)