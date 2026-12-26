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
    None = 0b11111111,             // 0xFF
    ChargeTimeout = 0b10011,       // 0x13
    OverVoltage = 0b01101,         // 0x0D
    MajorOverVoltage = 0b11111,    // 0x1F
    ChargeKickOverlap = 0b01010,   // 0x0A
    BreakbeamBlockage = 0b00011,   // 0x03
    NoCharge = 0b11100,            // 0x1C
    NoDischarge = 0b01011,         // 0x0B
    ContinuousCharging = 0b10111,  // 0x17
    ContinuousDischarge = 0b00100, // 0x04
    Unknown = 0b10101,             // 0x15
};

struct __attribute__((packed)) kicker_command_t {
    uint8_t _num1;
    ShootMode sm;
    TriggerMode tm;
    uint8_t kick_str;
    ChargeAllowed charge;
    uint8_t watchdog;
    uint8_t _num2;
};

struct __attribute__((packed)) kicker_status_t {
    uint8_t voltage;
    BallSense bs;
    KickerError error;
};

/* Kicker Register Layout */
enum class KickerReg : uint8_t {
    // Who am I verification register R
    WhoAmI = 0x00,
    // Complete command check, increment with each new command R/W
    CheckNum1 = 0x01,
    // Shoot Mode R/W (0 = Chip | 1 = Kick)
    ShootMode = 0x02,
    // Trigger Mode R/W (0 = Disabled | 1 = Breakbeam | 2 = Immediate)
    // Setting a trigger mode will cause the kicker to attempt to kick, setting it to disabled on success
    TriggerMode = 0x03,
    // Kick Strength R/W (0 - 15)
    KickStrength = 0x04,
    // Charge Allowed R/W (0 = No Charge | 1 = Charge Allowed)
    ChargeAllowed = 0x05,
    // Heart beat reg for watchdog reset W
    Watchdog = 0x06,
    // Copy of CheckNum1 to confirm full message read R/W
    CheckNum2 = 0x07,
    // Charge voltage R 
    Voltage = 0x10,
    // Ball sensed R (0 = None | 1 = Breakbeam Broken)
    BallSensed = 0x11,
    // Error Report R (See error table)
    Error = 0x12,
    // Write to restart kicker W
    Restart = 0x20,
};

// Read a full kicker_status_t from this reg to get all info at once R
#define KICKER_REG_STATUS KickerReg::Voltage
// By writing a full kicker_command_t to this reg it will update all values at once W
#define KICKER_REG_COMMAND KickerReg::CheckNum1
