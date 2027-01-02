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
#include <string.h>

static uint32_t sent = 0;
static uint8_t seq = 0;

static void send_msg(void *msg, PowerProtocol::MsgType msg_type) {
  uint8_t len = PowerProtocol::finish_message(msg, msg_type, seq);
  if (len == 0) {
    return;
  }
  uart_write_blocking(UART_COMMAND, (uint8_t *)msg, len);
  seq++;
  sent++;
}

void core0_main() {
  uint64_t last_print = 0;
  uint64_t last_rx = 0;
  uint32_t recieved = 0;
  uint64_t last_init = 0;
  uint64_t last_ping_rx = 0;
  bool linked = false;
  PowerProtocol::StreamParser parser;

  while (true) {
    uint64_t now = time_us_64();
    if (uart_is_readable(UART_COMMAND)) {
      parser.push(uart_getc(UART_COMMAND));
      last_rx = now;
    }

    // If the line has been quiet for 10 ms, don't wait for a cut-off message
    while (parser.next(now - last_rx > 10'000)) {
      recieved++;
      switch (parser.type()) {
      case PowerProtocol::MsgType::Ping: {
        last_ping_rx = now;
        PowerProtocol::PongMsg pong;
        send_msg(&pong, PowerProtocol::MsgType::Pong);
        break;
      }
      case PowerProtocol::MsgType::InitAck: {
        PowerProtocol::InitAckMsg ack;
        memcpy(&ack, parser.message(), sizeof(ack));
        if (ack.protocol_version == PowerProtocol::PROTOCOL_VERSION) {
          linked = true;
          last_ping_rx = now;
        } else {
          printf("ERROR: MISMATCHED PROTOCOLS! Power Ver: %d, Control Ver: %d. "
                 "Ensure matching protocols before continuing\n",
                 PowerProtocol::PROTOCOL_VERSION, ack.protocol_version);
        }
        break;
      }
      default:
        break; // not handled yet
      }
    }

    if (linked && now - last_ping_rx > LINK_TIMEOUT_US)
      linked = false;
    if (!linked && now - last_init >= INIT_PERIOD_US) {
      last_init = now;
      PowerProtocol::InitMsg init_msg;
      init_msg.protocol_version = PowerProtocol::PROTOCOL_VERSION;
      init_msg.board_revision = PowerProtocol::BoardRev::V1_1;
      init_msg.last_fault = PowerProtocol::FaultCode::None;
      memcpy(init_msg.firmware_commit, "0000000", 7);
      send_msg(&init_msg, PowerProtocol::MsgType::Init);
    }

    if (now - last_print >= 1000000) {
      last_print = now;
      printf("linked: %d, sent: %lu, received: %lu\n", linked, sent, recieved);
    }
  }
}
