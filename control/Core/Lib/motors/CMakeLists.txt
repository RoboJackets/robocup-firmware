add_library(motors STATIC src/motors.cpp)

target_include_directories(motors PUBLIC include)

target_link_libraries(motors PUBLIC stm32cubemx protocols)

target_compile_options(motors PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)