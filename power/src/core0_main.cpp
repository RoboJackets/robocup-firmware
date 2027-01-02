#include "constants.h"
#include "crc32.h"
#include "drivers/ina226.h"
#include "drivers/lm75.h"
#include "hardware.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "pico/flash.h"
#include "pico/stdlib.h"
#include "power_parser.hpp"
#include <stdio.h>

void core0_main() {
  uint64_t last_print = 0;
  uint64_t last_rx = 0;
  uint32_t recieved = 0;
  uint32_t sent = 0;
  uint8_t seq = 0;
  PowerProtocol::StreamParser parser;

  while(true) {
    uint64_t now = time_us_64();
    if (uart_is_readable(UART_COMMAND)) {
      parser.push(uart_getc(UART_COMMAND));
      last_rx = now;
    }

    // If the line has been quiet for 10 ms, don't wait for a cut-off message
    while (parser.next(now - last_rx > 10'000)) {
      recieved++;
      if (parser.type() == PowerProtocol::MsgType::Ping) {
        PowerProtocol::PongMsg pong;
        uint8_t len = PowerProtocol::finish_message(
            &pong, PowerProtocol::MsgType::Pong, seq);
        uart_write_blocking(UART_COMMAND, (uint8_t *)&pong, len);
        seq++;
        sent++;
      }
    }

    if (now - last_print >= 1000000){
      last_print = now;
      printf("sent: %lu, received: %lu\n", sent, recieved);
    }
  }
};