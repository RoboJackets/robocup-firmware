#pragma once

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/i2c_slave.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/adc.h"
#include "hardware/watchdog.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "config.hpp"
#include "pins.hpp"
#include "i2c_kicker.hpp"

#define GPIO_OUTPUT_INIT(pin) do { gpio_init(pin); gpio_set_dir(pin, GPIO_OUT); } while(0)
#define GPIO_INPUT_INIT(pin) do { gpio_init(pin); gpio_set_dir(pin, GPIO_IN); } while(0)

void hv_led_out(uint8_t pattern);
void gp_led_out(uint8_t pattern);

uint16_t read_bb(void);
uint16_t read_hv(void);

void kick(uint8_t str, ShootMode sm);

void hard_shutdown(void);
void suicide_protocol(void);

void error_handler(KickerError err);