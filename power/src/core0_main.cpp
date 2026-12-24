#include "constants.h"
#include "crc32.h"
#include "drivers/ina226.h"
#include "drivers/lm75.h"
#include "hardware.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "pico/flash.h"
#include "pico/stdlib.h"
#include "uart_power.h"
#include <stdio.h>

void core0_main() {

  uint8_t buf[] = {0, 1, 2, 3, 4, 5, 6};

  while (true) {
    printf("Checksum: %u\n", crc32(buf, sizeof(buf)));
    sleep_ms(1000);
  }
};