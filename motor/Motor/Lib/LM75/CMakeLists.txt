add_library(LM75 STATIC src/lm75.c)

target_include_directories(LM75 PUBLIC include)

target_link_libraries(LM75 PUBLIC stm32cubemx common)

target_compile_options(LM75 PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)