add_library(kicker STATIC src/kicker.cpp)

target_include_directories(kicker PUBLIC include)

target_link_libraries(kicker PUBLIC stm32cubemx common)

target_compile_options(kicker PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)