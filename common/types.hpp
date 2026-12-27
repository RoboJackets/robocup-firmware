// Commonly needed types and accompanying logging functions

#pragma once

#include <stdint.h>

enum class Team : uint8_t {
    Blue = 0,
    Yellow = 1,
};

const char* team_to_str(Team team);

enum class ShootMode : uint8_t {
    Chip = 0,
    Kick = 1,
};

const char* shootmode_to_str(ShootMode sm);

enum class TriggerMode : uint8_t {
    Disabled = 0,
    Breakbeam = 1,
    Immediate = 2,
};

const char* triggermode_to_str(TriggerMode tm);

enum class BallSense : uint8_t {
    None = 0,
    Triggered = 1,
};

enum class ChargeAllowed : uint8_t {
    StandDown = 0,
    Allowed = 1,
};

// Dummy command packet based on previous robot design
struct __attribute__((packed)) robot_command_t {
    Team team = Team::Blue;
    uint8_t id = 0;
    ShootMode sm = ShootMode::Kick;
    TriggerMode tm = TriggerMode::Disabled;
    uint8_t kick_str = 0;
    int8_t dribbler_speed = 0;
    int16_t body_x = 0;
    int16_t body_y = 0;
    int16_t body_w = 0;
};

// Dummy status message based on previous robot design
struct __attribute__((packed)) robot_status_t {
    Team team = Team::Blue;
    uint8_t id = 0;
    BallSense bs = BallSense::None;
    bool kick_status = false;
    bool kick_healthy = false;
    uint8_t battery_percent = 0;
    uint8_t motor_errors = 0;
};