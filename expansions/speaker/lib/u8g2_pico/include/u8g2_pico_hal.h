// u8g2_pico_hal.h
#pragma once
#include "u8g2.h"
#include "hardware/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

void u8g2_pico_set_i2c(i2c_inst_t *i2c);   // call before setup
bool u8g2_pico_send_buffer(u8g2_t *u8g2);
uint8_t u8x8_byte_pico_hw_i2c(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr);
uint8_t u8x8_gpio_and_delay_pico(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr);

#ifdef __cplusplus
}
#endif