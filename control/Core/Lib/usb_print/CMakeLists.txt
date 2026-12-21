add_library(usb_print STATIC src/usb_print.c)

target_include_directories(usb_print PUBLIC include)

target_link_libraries(usb_print PUBLIC stm32cubemx)

target_compile_options(usb_print PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)