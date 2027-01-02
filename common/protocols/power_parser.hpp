#pragma once

#include <stdint.h>

#include "uart_power.hpp"

namespace PowerProtocol {

/**
 * @brief Get the full length of a message, from magic to checksum
 *
 * @param type message type
 * @return length in bytes, or 0 if the type is unknown
 */
uint8_t message_length(MsgType type);

/**
 * @brief Fill in a message's magic, type, seq and checksum so it can be sent
 *
 * Fill in the data fields first, as the checksum covers them.
 *
 * @param msg message to finish. Must be the struct that matches type
 * @param type message type
 * @param seq sender's message counter
 * @return number of bytes to send, or 0 if the type is unknown
 */
uint8_t finish_message(void *msg, MsgType type, uint8_t seq);

/**
 * @brief Finds valid messages in a stream of received bytes
 *
 * UART has no marker for where a message starts or ends, so this keeps the most
 * recent bytes and checks whether the front of the buffer is a valid message:
 *
 *   1. The first two bytes must be MAGIC_LOW then MAGIC_HIGH
 *   2. The third byte must be a known message type, which gives the length
 *   3. Once that many bytes have arrived, the checksum must match
 *
 * If any check fails, only ONE byte is dropped and the checks start again from
 * the next byte. This way a corrupted or cut-off message can't take the good
 * messages behind it down with it.
 *
 * Usage:
 *
 *   parser.push(byte);
 *   while (parser.next()) {
 *     // handle parser.type() and parser.message()
 *   }
 */
class StreamParser {
public:
  /**
   * @brief Add one received byte
   *
   * Call next() after every byte, so the buffer never fills up.
   *
   * @param byte byte received
   */
  void push(uint8_t byte);

  /**
   * @brief Look for the next valid message
   *
   * Call until it returns false, as one byte can complete several messages
   * after a corrupted one is skipped.
   *
   * @param line_idle true if no bytes have arrived for a while (10 ms is
   * plenty). Messages are sent in one go, so anything still incomplete was cut
   * off and is skipped instead of waited for
   * @return true if a message was found, false if more bytes are needed
   */
  bool next(bool line_idle = false);

  /**
   * @brief Get the type of the last message found by next()
   */
  MsgType type() const;

  /**
   * @brief Get the last message found by next()
   *
   * @return pointer to the raw message. Copy it into the matching struct with
   * memcpy. Valid until next() finds another message
   */
  const uint8_t *message() const { return _msg; }

private:
  /**
   * @brief Remove bytes from the front of the buffer
   */
  void drop(uint8_t count);

  uint8_t _buf[MAX_MSG_LEN] = {}; // received bytes that aren't a message yet
  uint8_t _count = 0;             // number of bytes in _buf
  uint8_t _msg[MAX_MSG_LEN] = {}; // last valid message
};

} // namespace PowerProtocol
