#pragma once

#include <stdint.h>

#define MOTOR_COMMAND_MAGIC 0x7ABBCC7A
#define MOTOR_STATUS_MAGIC 0x88

#define VELOCITY_SCALE_FACTOR 1000.0f

struct __attribute__((packed)) motor_status_t {
    int32_t velocity;
    int32_t velocity_setpoint;
    int16_t current_mA;
    int16_t current_setpoint_mA;
    int16_t duty_m;
    int8_t motor_direction;
    int8_t motor_coast;
    uint8_t amb_temp;
    uint8_t motor_temp;
    uint8_t die_temp;
    uint8_t magic;
};

struct __attribute__((packed)) motor_command_t {
    int32_t velocity;
    uint32_t _b1;
    uint32_t _b2;
    uint32_t _b3;
    uint32_t magic;
};