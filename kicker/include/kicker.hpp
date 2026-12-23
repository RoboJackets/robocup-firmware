#pragma once

#define GPIO_OUTPUT_INIT(pin) do { gpio_init(pin); gpio_set_dir(pin, GPIO_OUT); } while(0)
#define GPIO_INPUT_INIT(pin) do { gpio_init(pin); gpio_set_dir(pin, GPIO_IN); } while(0)

void hv_led_out(uint8_t pattern);
void gp_led_out(uint8_t pattern);

uint16_t read_bb(void);
uint16_t read_hv(void);