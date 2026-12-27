add_library(motion STATIC src/motion.cpp)

target_include_directories(motion PUBLIC include)

target_link_libraries(motion PUBLIC stm32cubemx eigen)

target_compile_options(motion PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)