#include "power_parser.hpp"

#include <stddef.h>
#include <string.h>

#include "crc32.h"

namespace PowerProtocol {

// Every message starts and ends the same way, so any of them gives the offsets
constexpr uint8_t TYPE_OFFSET = offsetof(PingMsg, msg_type);
constexpr uint8_t SEQ_OFFSET = offsetof(PingMsg, seq);
constexpr uint8_t CHECKSUM_LEN = sizeof(PingMsg::checksum);

uint8_t message_length(MsgType type) {
  // No default case, so the compiler warns if a new type is missing here
  switch (type) {
  case MsgType::Ping:
    return sizeof(PingMsg);
  case MsgType::Temp:
    return sizeof(TempMsg);
  case MsgType::ShutdownOk:
    return sizeof(ShutdownOkMsg);
  case MsgType::ShutdownHard:
    return sizeof(ShutdownHardMsg);
  case MsgType::InitAck:
    return sizeof(InitAckMsg);
  case MsgType::FaultAck:
    return sizeof(FaultAckMsg);
  case MsgType::Pong:
    return sizeof(PongMsg);
  case MsgType::Status:
    return sizeof(StatusMsg);
  case MsgType::ShutdownReq:
    return sizeof(ShutdownReqMsg);
  case MsgType::Init:
    return sizeof(InitMsg);
  case MsgType::Fault:
    return sizeof(FaultMsg);
  }
  return 0;
}

uint8_t finish_message(void *msg, MsgType type, uint8_t seq) {
  const uint8_t length = message_length(type);
  if (length == 0) {
    return 0;
  }

  uint8_t *bytes = static_cast<uint8_t *>(msg);
  bytes[0] = MAGIC_LOW;
  bytes[1] = MAGIC_HIGH;
  bytes[TYPE_OFFSET] = static_cast<uint8_t>(type);
  bytes[SEQ_OFFSET] = seq;

  // The checksum covers everything before it
  const uint8_t checksum_offset = length - CHECKSUM_LEN;
  const uint32_t checksum = crc32(bytes, checksum_offset);
  memcpy(&bytes[checksum_offset], &checksum, CHECKSUM_LEN);

  return length;
}

void StreamParser::push(uint8_t byte) {
  // Only possible if next() wasn't called. Keep the newest bytes
  if (_count == MAX_MSG_LEN) {
    drop(1);
  }
  _buf[_count++] = byte;
}

bool StreamParser::next(bool line_idle) {
  while (_count > 0) {
    // 1. Does the buffer start with the magic?
    if (_buf[0] != MAGIC_LOW || (_count > 1 && _buf[1] != MAGIC_HIGH)) {
      drop(1);
      continue;
    }

    // 2. Is the type known? Until it arrives, we can't tell the length
    bool complete = false;
    uint8_t length = 0;
    if (_count > TYPE_OFFSET) {
      length = message_length(static_cast<MsgType>(_buf[TYPE_OFFSET]));
      if (length == 0) {
        drop(1);
        continue;
      }
      complete = _count >= length;
    }

    // Wait for the rest, unless the line went quiet and it isn't coming
    if (!complete) {
      if (!line_idle) {
        return false;
      }
      drop(1);
      continue;
    }

    // 3. Does the checksum match?
    const uint8_t checksum_offset = length - CHECKSUM_LEN;
    uint32_t received;
    memcpy(&received, &_buf[checksum_offset], CHECKSUM_LEN);
    if (crc32(_buf, checksum_offset) != received) {
      drop(1);
      continue;
    }

    memcpy(_msg, _buf, length);
    drop(length);
    return true;
  }
  return false;
}

MsgType StreamParser::type() const {
  return static_cast<MsgType>(_msg[TYPE_OFFSET]);
}

void StreamParser::drop(uint8_t count) {
  _count -= count;
  memmove(_buf, &_buf[count], _count);
}

} // namespace PowerProtocol
