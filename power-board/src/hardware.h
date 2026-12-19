#pragma once

#include "hardware/i2c.h"
#include "hardware/uart.h"

/* configuration */

/**
 * @brief Initializes all hardware. Should be called once on boot
 */
void hardware_init();

/**
 * @brief Send a SHUTDOWN message to the other core via the FIFO, then
 * @brief print @a msg and blink SOS on the system LED, busy-waiting and
 * @brief repeating, indicating a critical error
 */
void critical_panic(const char *msg);

/* Pin Definitions */

// Indicators (rail enables)
#define IND_VBATT_PIN 32
#define IND_12V_PIN 22
#define IND_5V_PIN 8
#define IND_3_3V_PIN 20

// Indicators (system)
#define IND_SYSTEM_PIN 2
#define IND_ESTOP_PIN 46

// Indicators (cooling system)
#define IND_OVERTEMP_PIN 5
#define IND_COOL_CH1_PIN 3
#define IND_COOL_CH2_PIN 4

// Rail enables
#define EN_VBATT_PIN 47
#define EN_12V_PIN 24
#define EN_5V_PIN 9
#define EN_3_3V_PIN 21

// Rail OK lines
#define OK_VBATT_PIN 34
#define OK_12V_PIN 23

// Current Sense Alert
#define INT_CURRENT_PIN 39

// Battery balance leads (gpio pins)
#define BATT_CELL0_PIN 40
#define BATT_CELL1_PIN 41
#define BATT_CELL2_PIN 42
#define BATT_CELL3_PIN 43
#define BATT_CELL4_PIN 44

// Battery balance leads (adc channels)
#define BATT_CELL0_CH 0
#define BATT_CELL1_CH 1
#define BATT_CELL2_CH 2
#define BATT_CELL3_CH 3
#define BATT_CELL4_CH 4

// Switches
#define SW_POWER_PIN 1
#define SW_ESTOP_PIN 45

// I2C0 (temperature sense)
#define I2C0_SCL_PIN 13
#define I2C0_SDA_PIN 12
#define I2C_TEMP i2c0
#define I2C_TEMP_ADDR 0x48

// I2C1 (current sense)
#define I2C1_SCL_PIN 35
#define I2C1_SDA_PIN 38
#define I2C_CURRENT i2c1
#define I2C_CURRENT_ADDR 0x40

// UART0 (to control board)
#define UART0_TX_PIN 14
#define UART0_RX_PIN 15
#define UART_COMMAND uart0

// Cooling System
#define PWM_FAN_PIN 17
#define PWM_SERVO_PIN 18