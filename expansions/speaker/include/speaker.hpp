#pragma once

#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/i2c_slave.h"
#include "hardware/i2c.h"
#include "hardware/irq.h"

#include "config.hpp"
#include "pins.hpp"
#include "i2c_speaker.hpp"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "ff.h"
#include "f_util.h"
#include "u8g2_pico_hal.h"
#include "i2s_audio.hpp"
#include "eyes.hpp"