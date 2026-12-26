add_library(imu STATIC src/imu.cpp)

target_include_directories(imu PUBLIC include)

target_link_libraries(imu PUBLIC stm32cubemx)

target_compile_options(imu PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)