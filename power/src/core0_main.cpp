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
#include "power_parser.h"
#include <stdio.h>

void core0_main() {
  //uint64_t last_ping = 0;
  uint64_t last_print = 0;
  uint32_t recieved = 0;
  uint32_t sent = 0;
  uint8_t seq = 0;
  POWER_PARSER p;
  power_parser_reset(&p);

  while(true) {
    uint64_t now = time_us_64();
    /* Loopback Test
    if (now - last_ping >=100000){
      last_ping = now;
      POWER_PING_MSG ping;
      uint8_t len = power_msg_finish(&ping, POWER_PING, seq);
      uart_write_blocking(UART_COMMAND, (uint8_t *)&ping, len);
      seq++;
      sent++;
    }
    while (uart_is_readable(UART_COMMAND)){
      bool result = power_parser_feed(&p, uart_getc(UART_COMMAND));
      if (result)
        recieved++;
    }
    */
    while (uart_is_readable(UART_COMMAND)) {
      if (power_parser_feed(&p, uart_getc(UART_COMMAND))) {
        recieved++;
        if (p.buf[2] == POWER_PING) {
          POWER_PONG_MSG pong;
          uint8_t len = power_msg_finish(&pong, POWER_PONG, seq);
          uart_write_blocking(UART_COMMAND, (uint8_t *)&pong, len);
          seq++;
          sent++;
        }
      }
    }
    if (now - last_print >= 1000000){
      last_print = now;
      printf("sent: %lu, received: %lu\n", sent, recieved);
    }
  }
};