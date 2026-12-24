#pragma once

#include <stdint.h>

// Annoyingly, C and C++ spells this differently
#if defined(__cplusplus)
#define STATIC_ASSERT(cond) static_assert(cond)
#else
#define STATIC_ASSERT(cond) _Static_assert(cond)
#endif

#define POWER_UART_BAUD 115200
#define POWER_PROTOCOL_VERSION 2
#define POWER_MSG_MAGIC 0x4A52 // "RJ" in LE

enum POWER_MSG_TYPE {
  /* Control Board -> Power Board */
  POWER_PING = 0x0,          // heartbeat for responsiveness
  POWER_TEMP = 0x1,          // system-wide temperature readings
  POWER_SHUTDOWN_OK = 0x2,   // soft-shutdown finished
  POWER_SHUTDOWN_HARD = 0x3, // hard shutdown requested
  POWER_INIT_ACK = 0x4,
  POWER_FAULT_ACK = 0x5,

  /* Power Board -> Control Board */
  POWER_PONG = 0x10,         // reply to heartbeat
  POWER_STATUS = 0x11,       // statistics from the power board
  POWER_SHUTDOWN_REQ = 0x12, // request for soft shutdown
  POWER_INIT = 0x13,         // notification that all power rails are ready
  POWER_FAULT = 0x14,
};

enum FAULT_SEVERITY {
  //severity codes for control board-side power error handling
  FAULT_WARNING = 0x0,             // monitor system thats giving warning (slightly high current, slight overheating, etc.)
  FAULT_CRITICAL = 0x1,            // act before the deadline or I'll cut power
  FAULT_SHUTDOWN = 0x2,            // already cut power
};

enum POWER_FAULT_CODE {
  FAULT_NONE         = 0x0, // clean shutdown, nothing to report
  FAULT_LOW_BATTERY  = 0x1, // a cell is low. value = lowest cell, mV
  FAULT_UNDERVOLTAGE = 0x2, // whole input dropped. value = pack mV
  FAULT_OVERCURRENT  = 0x3, // value = current, 10 mA steps
  FAULT_OVERTEMP     = 0x4, // value = board temp, 0.25 C steps
  FAULT_12V_RAIL     = 0x5, // 12 V didn't start, or dropped out
  FAULT_LOAD_SWITCH  = 0x6, // main switch stuck, damaged or not turning on
  FAULT_SENSOR       = 0x7, // current or temp sensor not responding
  FAULT_ESTOP        = 0x8, // e-stop pressed
};

enum POWER_BOARD_REV { POWER_V1_0 = 0x10, POWER_V1_1 = 0x11};

// Control -> Power PING_MSG
#pragma pack(push, 1)
typedef struct POWER_PING_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq; // sender counter, wraps at 256
  /* Data start */

  /* Data end */
  uint32_t checksum;
} POWER_PING_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_PING_MSG) == 8);

// Control -> Power TEMP_MSG
#pragma pack(push, 1)
typedef struct POWER_TEMP_MSG {
  uint16_t magic;
  uint8_t msg_type;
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
} POWER_TEMP_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_TEMP_MSG) == 14);

// Control -> Power POWER_SHUTDOWN_OK
#pragma pack(push, 1)
typedef struct POWER_SHUTDOWN_OK_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /* Data start */

  /* Data end */
  uint32_t checksum;
} POWER_SHUTDOWN_OK_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_SHUTDOWN_OK_MSG) == 8);

// Control -> Power POWER_SHUTDOWN_HARD
#pragma pack(push, 1)
typedef struct POWER_SHUTDOWN_HARD_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /* Data start */

  /* Data end */
  uint32_t checksum;
} POWER_SHUTDOWN_HARD_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_SHUTDOWN_HARD_MSG) == 8);

// Power -> Control PONG_MSG
#pragma pack(push, 1)
typedef struct POWER_PONG_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq; // sender counter, wraps at 256
  /* Data start */

  /* Data end */
  uint32_t checksum;
} POWER_PONG_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_PONG_MSG) == 8);

// Power -> Control POWER_STATUS
#pragma pack(push, 1)
typedef struct POWER_STATUS_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /* Data start */
  float bus_voltage;     // system bus voltage (Volts)
  float bus_current;     // system current draw (Amps)
  float bus_power;       // system power draw (Watts)
  double bus_energy;     // (est) energy usage since battery installed, Joules
  uint8_t cool_channels; // last 2 bits are for ch1 and ch2 enable
  uint8_t fan_duty;      //  duty cycle of onboard fan 0-255
  int16_t temp_ambient;  // Ambient temp, °C, LSB = 0.25°C
  uint8_t vbatt_cell0;   // Voltage of battery cell 0, LSB = 20 mV
  uint8_t vbatt_cell1;   // Voltage of battery cell 1, LSB = 20 mV
  uint8_t vbatt_cell2;   // Voltage of battery cell 2, LSB = 20 mV
  uint8_t vbatt_cell3;   // Voltage of battery cell 3, LSB = 20 mV
  uint8_t vbatt_cell4;   // Voltage of battery cell 4, LSB = 20 mV
  uint8_t batt_percent;  // SoC estimation of battery , %
  /* Data end */
  uint32_t checksum;
} POWER_STATUS_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_STATUS_MSG) == 38);

// Power -> Control POWER_SHUTDOWN_REQ
#pragma pack(push, 1)
typedef struct POWER_SHUTDOWN_REQ_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t reason;        // one of POWER_FAULT_CODE, FAULT_NONE = power button
  uint16_t deadline_ms;  // time control has before power is cut
  /* Data end */
  uint32_t checksum;
} POWER_SHUTDOWN_REQ_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_SHUTDOWN_REQ_MSG) == 11);

// Power -> Control POWER_INIT
#pragma pack(push, 1)
typedef struct POWER_INIT_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /* Data start */
  uint8_t protocol_version;   // confirm same message layout
  uint8_t board_revision;     // one of POWER_BOARD_REV
  uint8_t last_fault;         // reason for last shut down
  uint8_t firmware_commit[7]; // 7 chars of git commit hash of power firmware
  /* Data end */
  uint32_t checksum;
} POWER_INIT_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_INIT_MSG) == 18);

//Control -> Power POWER_INIT
#pragma pack(push, 1)
typedef struct POWER_INIT_ACK_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /*Data start*/
  uint8_t protocol_version; // send back control's message layout
  /*Data end*/
  uint32_t checksum;
} POWER_INIT_ACK_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_INIT_ACK_MSG) == 9);

//Power -> Control POWER_FAULT
#pragma pack(push, 1)
typedef struct POWER_FAULT_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /*Data start*/
  uint8_t event_id;      // id of fault
  uint8_t severity;      // warning, critical, shutdown
  uint8_t fault_code;    // indication of what is wrong
  uint8_t active;        // 1 = started, 0 = cleared
  int16_t value;         // data that triggered fault
  uint16_t deadline_ms;  // time for control to act on fault
  /*Data end*/
  uint32_t checksum;
} POWER_FAULT_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_FAULT_MSG) == 16);

//Control -> Power POWER_FAULT
#pragma pack(push, 1)
typedef struct POWER_FAULT_ACK_MSG {
  uint16_t magic;
  uint8_t msg_type;
  uint8_t seq;
  /*Data start*/
  uint8_t event_id; // fault being addressed
  uint8_t result;   // handled = 1, unhandled/unable = 0
  /*Data end*/
  uint32_t checksum;
} POWER_FAULT_ACK_MSG;
#pragma pack(pop)
STATIC_ASSERT(sizeof(POWER_FAULT_ACK_MSG) == 10);

