add_library(speaker STATIC src/speaker.cpp)

target_include_directories(speaker PUBLIC include)

target_link_libraries(speaker PUBLIC stm32cubemx common)

target_compile_options(speaker PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)