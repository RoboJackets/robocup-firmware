#pragma once

#include <stdint.h>

/**
 * UART protocol between the control board (STM32) and the power board (RP2350).
 *
 * Every message has the same wrapper around its data:
 *
 *   magic (2) | msg_type (1) | seq (1) | data (0 or more) | checksum (4)
 *
 * The checksum is a CRC-32 of every byte before it. All fields are sent in
 * little-endian order.
 */
namespace PowerProtocol {

// Messages are copied to and from the wire as raw bytes, so both ends must be
// little-endian
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
              "PowerProtocol only supports little-endian targets");

constexpr uint32_t UART_BAUD = 115200;
constexpr uint8_t PROTOCOL_VERSION = 2; // bump when a message layout changes

// Marks the start of every message. This is one 16-bit number, and the low byte
// is sent first
constexpr uint16_t MAGIC = 0x4A52;          // "RJ" in LE
constexpr uint8_t MAGIC_LOW = MAGIC & 0xFF; // 0x52, first byte on the wire
constexpr uint8_t MAGIC_HIGH = MAGIC >> 8;  // 0x4A, second byte on the wire

enum class MsgType : uint8_t {
  /* Control Board -> Power Board */
  Ping = 0x0,         // heartbeat for responsiveness
  Temp = 0x1,         // system-wide temperature readings
  ShutdownOk = 0x2,   // soft-shutdown finished
  ShutdownHard = 0x3, // hard shutdown requested
  InitAck = 0x4,      // reply to Init
  FaultAck = 0x5,     // reply to Fault

  /* Power Board -> Control Board */
  Pong = 0x10,        // reply to heartbeat
  Status = 0x11,      // statistics from the power board
  ShutdownReq = 0x12, // request for soft shutdown
  Init = 0x13,        // notification that all power rails are ready
  Fault = 0x14,       // a fault started or cleared
};

// How urgent a fault is for the control board
enum class FaultSeverity : uint8_t {
  Warning = 0x0,  // getting close to a limit (slightly high current, heat, etc.)
  Critical = 0x1, // act before the deadline or the power board cuts power
  Shutdown = 0x2, // power has already been cut
};

// What went wrong. The comment gives the units of FaultMsg::value
enum class FaultCode : uint8_t {
  None = 0x0,         // clean shutdown, nothing to report
  LowBattery = 0x1,   // a cell is low. value = lowest cell, mV
  Undervoltage = 0x2, // whole input dropped. value = pack mV, only seen in last_fault
  Overcurrent = 0x3,  // value = current, 10 mA steps
  Overtemp = 0x4,     // value = board temp, 0.25 C steps
  Rail12V = 0x5,      // 12 V didn't start, or dropped out
  Sensor = 0x6,       // current or temp sensor not responding
  Estop = 0x7,        // e-stop pressed, only seen in last_fault
};

// Set at build time, as the board can't detect its own revision
enum class BoardRev : uint8_t {
  V1_0 = 0x10,
  V1_1 = 0x11,
};

#pragma pack(push, 1)

/* Control Board -> Power Board */

struct PingMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq; // sender counter, wraps at 256
  /* Data start */

  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(PingMsg) == 8);

struct TempMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t temp_thermistor; // dribbler thermistor, °C
  uint8_t temp_dribbler;   // ambient from dribbler, °C
  uint8_t temp_drive0;     // ambient from drive 0, °C
  uint8_t temp_drive1;     // ambient from drive 1, °C
  uint8_t temp_drive2;     // ambient from drive 2, °C
  uint8_t temp_drive3;     // ambient from drive 3, °C
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(TempMsg) == 14);

struct ShutdownOkMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */

  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(ShutdownOkMsg) == 8);

struct ShutdownHardMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */

  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(ShutdownHardMsg) == 8);

struct InitAckMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t protocol_version; // control board's PROTOCOL_VERSION
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(InitAckMsg) == 9);

struct FaultAckMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t event_id; // fault being addressed
  uint8_t result;   // handled = 1, unhandled/unable = 0
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(FaultAckMsg) == 10);

/* Power Board -> Control Board */

struct PongMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq; // sender counter, wraps at 256
  /* Data start */

  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(PongMsg) == 8);

struct StatusMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  float bus_voltage;     // system bus voltage (Volts)
  float bus_current;     // system current draw (Amps)
  float bus_power;       // system power draw (Watts)
  double bus_energy;     // (est) energy usage since battery installed, Joules
  uint8_t cool_channels; // last 2 bits are for ch1 and ch2 enable
  uint8_t fan_duty;      // duty cycle of onboard fan 0-255
  int16_t temp_ambient;  // Ambient temp, °C, LSB = 0.25°C
  uint8_t vbatt_cell0;   // Voltage of battery cell 0, LSB = 20 mV
  uint8_t vbatt_cell1;   // Voltage of battery cell 1, LSB = 20 mV
  uint8_t vbatt_cell2;   // Voltage of battery cell 2, LSB = 20 mV
  uint8_t vbatt_cell3;   // Voltage of battery cell 3, LSB = 20 mV
  uint8_t vbatt_cell4;   // Voltage of battery cell 4, LSB = 20 mV
  uint8_t batt_percent;  // SoC estimation of battery, %
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(StatusMsg) == 38);

struct ShutdownReqMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  FaultCode reason;     // FaultCode::None = power button
  uint16_t deadline_ms; // time control has before power is cut
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(ShutdownReqMsg) == 11);

struct InitMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t protocol_version;   // power board's PROTOCOL_VERSION
  BoardRev board_revision;    // power board hardware revision
  FaultCode last_fault;       // reason for last shut down
  uint8_t firmware_commit[7]; // 7 chars of git commit hash of power firmware
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(InitMsg) == 18);

struct FaultMsg {
  uint16_t magic;
  MsgType msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t event_id;       // id of fault, stays the same when resent
  FaultSeverity severity; // how urgent it is
  FaultCode fault_code;   // indication of what is wrong
  uint8_t active;         // 1 = started, 0 = cleared
  int16_t value;          // data that triggered fault, units depend on fault_code
  uint16_t deadline_ms;   // time for control to act on fault
  /* Data end */
  uint32_t checksum;
};
static_assert(sizeof(FaultMsg) == 16);

#pragma pack(pop)

// Longest message, for sizing receive buffers
constexpr uint8_t MAX_MSG_LEN = sizeof(StatusMsg);

} // namespace PowerProtocol
