#pragma once

#include <stdint.h>
#include "types.hpp"

// Address of kicker
#define KICKER_I2C_ADDRESS 0x21

// Expected value from KICKER_REG_WHO_AM_I
#define KICKER_WHO_AM_I 0x88

// Kicker error enum from kicker code
// Actual errors are 5 bits due to kicker side formatting
enum class KickerError : uint8_t {
    None = 0b11111111,
    ChargeTimeout = 0b10011,
    OverVoltage = 0b01101,
    MajorOverVoltage = 0b11111,
    ChargeKickOverlap = 0b01010,
    BreakbeamBlockage = 0b00011,
    NoCharge = 0b11100,
    NoDischarge = 0b01011,
    ContinuousCharging = 0b10111,
    ContinuousDischarge = 0b00100,
    Unknown = 0b10101,
};

struct __attribute__((packed)) kicker_command_t {
    ShootMode sm;
    TriggerMode tm;
    uint8_t kick_str;
    bool charge_allowed;
    uint8_t watchdog;
};

struct __attribute__((packed)) kicker_status_t {
    uint8_t voltage;
    bool ball_sensed;
    KickerError error;
};

/* Kicker Register Layout */

// Who am I verification register R
#define KICKER_REG_WHO_AM_I 0x00
// By writing a full command struct to this reg it will update all values at once W
#define KICKER_REG_COMMAND 0x01
// Shoot Mode R/W (0 = Chip | 1 = Kick)
#define KICKER_REG_SHOOT_MODE 0x01
// Trigger Mode R/W (0 = Disabled | 1 = Breakbeam | 2 = Immediate)
// Setting a trigger mode will cause the kicker to attempt to kick, setting it to disabled on success
#define KICKER_REG_TRIGGER_MODE 0x02
// Kick Strength R/W (0 - 15)
#define KICKER_REG_KICK_STRENGTH 0x03
// Charge Allowed R/W (0 = No Charge | 1 = Charge Allowed)
#define KICKER_REG_CHARGE_ALLOWED 0x04
// Heart beat reg for watchdog reset W
#define KICKER_REG_WATCHDOG 0x05
// Read a full kicker_status_t from this reg to get all info at once
#define KICKER_REG_STATUS 0x06
// Charge voltage (V / 2) R 
#define KICKER_REG_VOLTAGE 0x06
// Ball sensed (1 = breakbeam broken) R
#define KICKER_BALL_SENSED 0x07
// Error Report R (See error table)
#define KICKER_REG_ERROR 0x08


