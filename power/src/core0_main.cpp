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
#include <string.h>

static uint32_t sent = 0;
static uint8_t seq = 0;

static void send_msg(void *msg, uint8_t msg_type){
  uint8_t len = power_msg_finish(msg, msg_type, seq);
  if (len == 0){
    return;
  }
  uart_write_blocking(UART_COMMAND, (uint8_t *)msg, len);
  seq++;
  sent++;
}

void core0_main() {
  //uint64_t last_ping = 0;
  uint64_t last_print = 0;
  uint32_t recieved = 0;
  uint64_t last_init = 0;
  uint64_t last_ping_rx = 0;
  bool linked = false;
  POWER_PARSER p;
  power_parser_reset(&p);

  while(true) {
    uint64_t now = time_us_64();
    while (uart_is_readable(UART_COMMAND)) {
      if (power_parser_feed(&p, uart_getc(UART_COMMAND))) {
        recieved++;
        switch (p.buf[2]) {
      case POWER_PING: {
        last_ping_rx = now;
        POWER_PONG_MSG pong;
        send_msg(&pong, POWER_PONG);
        break;
      }
      case POWER_INIT_ACK: {
        POWER_INIT_ACK_MSG ack;
        memcpy(&ack, p.buf, sizeof(ack));
        if (ack.protocol_version == POWER_PROTOCOL_VERSION){
          linked = true;
          last_ping_rx = now;
        } else {
          printf("ERROR: MISMATCHED PROTOCOLS! Power Ver: %lu, Control Ver: %lu. Ensure matching protocols before continuing", POWER_PROTOCOL_VERSION, ack.protocol_version);
        }
        break;
      }
    }
      }
    }

    if (linked && now - last_ping_rx > LINK_TIMEOUT_US)
      linked = false;
    if (!linked && now - last_init >= INIT_PERIOD_US){
      last_init = now;
      POWER_INIT_MSG init_msg;
      init_msg.protocol_version = POWER_PROTOCOL_VERSION;
      init_msg.board_revision = POWER_V1_1;
      init_msg.last_fault = FAULT_NONE;
      memcpy(init_msg.firmware_commit, "0000000", 7);
      send_msg(&init_msg, POWER_INIT);
    }
    if (now - last_print >= 1000000) {
      last_print = now;
      printf("linked: %d, sent: %lu, received: %lu\n", linked, sent, recieved);
    }
  }
};