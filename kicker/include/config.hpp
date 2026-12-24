#pragma once

#define DEBUG 1

#define BB_TASK_FREQUENCY_MS 1000 / 100 // 100Hz
#define HV_TASK_FREQUENCY_MS 1000 / 100 // 100Hz
#define WD_TASK_FREQUENCY_MS 1000 / 10 // 10Hz
#define Kicker_TASK_FREQUENCY_MS 1000 / 10 // 10Hz

#define I2C_CTRL_FREQ 400 * 1000
#define I2C_MEM_SIZE 128

#define WATCHDOG_TIMEOUT_MS 1000

#define CHARGE_SYNC_EN 1
#define CHARGE_SYNC_FREQ 100000 // Hz

#define BB_THRESHOLD 500
#define KALPHA_BB 128
#define BB_BLOCKAGE_CHECK_MS 100

#define VOLT_RANGE 3.3 / 4096.0 // Pico Vref vs ADC
#define HV_CONVERSION 250 / 2.025 * VOLT_RANGE // Voltage scale with divider values
#define KALPHA_HV 200

#define HV_OVERVOLT 210
#define HV_OVEROVERVOLT 250
#define HV_MAX 180
#define HV_MIN 10

#define MAX_KICK_STR 20
#define MAX_KICK_TIME_US 20200
#define KICK_COOLDOWN_MS 200
#define CHARGE_COOLDOWN_MS 100

// Error checking values
#define CHARGE_TIMEOUT_MS 20000
#define MIN_VOLT_DROP 5

// Enables for specific errors
#define E_OVER_VOLTAGE 1
#define E_MAJOR_OVER_VOLTAGE 1
#define E_CONTINUOUS_CHARGING 1
#define E_CONTINUOUS_DISCHARGING 1
#define E_NO_CHARGE 1
#define E_CHARGE_TIMEOUT 1
#define E_NO_DISCHARGE 1
#define E_BB_BLOCKAGE 1