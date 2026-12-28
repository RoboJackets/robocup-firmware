#pragma once

// Enables debug logging
#define DEBUG 0
// Disables all error checking (UNSAFE)
#define DISABLE_ERRORS 0

#define BB_TASK_FREQUENCY_MS 1000 / 100 // 100Hz
#define HV_TASK_FREQUENCY_MS 1000 / 40 // 40Hz (Changing this requires changing hv hist logic)
#define WD_TASK_FREQUENCY_MS 1000 / 10 // 10Hz
#define BTN_TASK_FREQUENCY_MS 1000 / 5 // 5Hz
#define Kicker_TASK_FREQUENCY_MS 1000 / 50 // 50Hz

#define I2C_CTRL_FREQ 400 * 1000
// Size of I2C register space (bytes)
#define I2C_MEM_SIZE 128

// Max time between commands before shutting down kicking and charging
#define WATCHDOG_TIMEOUT_MS 1000
// Put in watchdog reg to disable watchdog for a time (used by buttons)
#define WATCHDOG_OVERRIDE 0x67
// Time to disable watchdog check for on override
#define WATCHDOG_OVERRIDE_TIME_MS 30000

#define BTN_DEBOUNCE_MS 100

// Enables charge sync pwm
#define CHARGE_SYNC_EN 1
#define CHARGE_SYNC_FREQ 100000 // Hz

// Threshold value to mark as a breakbeam trigger (raw adc comparison)
#define BB_THRESHOLD 400
// Amount of new measurment to use for smoothed BB avg (KALPHA/255)
#define KALPHA_BB 128
// Delay from startup till checking for BB blockage (Ensure it is not blocked during startup)
#define BB_BLOCKAGE_CHECK_MS 100

// Pico Vref vs ADC
#define VOLT_RANGE 3.3 / 4096.0
// Voltage scale with divider values
#define HV_CONVERSION 250 / 2.025 * VOLT_RANGE
// Amount of new measurment to use for smoothed HV avg (KALPHA/255)
#define KALPHA_HV 200

// Max allowed cap voltage
#define HV_MAX 180
// Minimum voltage cared about
#define HV_MIN 10
// First level of over voltage
#define HV_OVERVOLT 210
// Second level of over voltage (WILL KILL ITSELF AT THIS LEVEL)
#define HV_OVEROVERVOLT 250

// Kick str must be (0-MAX_KICK_STR)
#define MAX_KICK_STR 15
// Measured time to fully discharge caps
#define MAX_KICK_TIME_US 28200
// Minimum time that must be waited between kicks
#define KICK_COOLDOWN_MS 200
// Minimum time that must be waited between charges
#define CHARGE_COOLDOWN_MS 100

/* Error checking values */
// Maximum time to charge caps before assuming issue
#define CHARGE_TIMEOUT_MS 20000
// Minimum drop in voltage from a kick
#define MIN_VOLT_DROP 2
// Time till check allowed for no charge
#define NO_CHARGE_TIMEOUT_MS 500
// Time till check allowed for continuous charging
#define CONT_CHARGE_TIMEOUT_MS 500
// Time till check allowed for continuous discharging
#define CONT_DCHG_TIMEOUT_MS 600


/* Enables for specific errors */

#define E_OVER_VOLTAGE 1
#define E_MAJOR_OVER_VOLTAGE 1
#define E_CONTINUOUS_CHARGING 1
#define E_CONTINUOUS_DISCHARGING 1
#define E_NO_CHARGE 1
#define E_CHARGE_TIMEOUT 1
#define E_NO_DISCHARGE 1
#define E_BB_BLOCKAGE 1