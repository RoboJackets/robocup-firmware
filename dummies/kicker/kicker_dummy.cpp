#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pico/i2c_slave.h"

#include "i2c_kicker.hpp"
#include "types.hpp"

#define I2C_MEM_SIZE 128

#define PIN_CTRL_SDA 12
#define PIN_CTRL_SCL 13
#define CTRL_I2C i2c0
#define CTRL_I2C_FREQ 400 * 1000

#define WATCHDOG_TIMEOUT_MS 1000

// I2C register information
struct i2c_mem_t {
    uint8_t mem[I2C_MEM_SIZE];
    uint16_t mem_address;
    bool mem_address_written;
} context;

// I2C Slave ISR
void __isr i2c_slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event) {
    switch (event) {
        case I2C_SLAVE_RECEIVE: // Master has written data to the Pico
            if (!context.mem_address_written) {
                // First byte sets the target register/memory address
                context.mem_address = i2c_read_byte_raw(i2c) % I2C_MEM_SIZE;
                context.mem_address_written = true;
            } else {
                // Subsequent bytes write into memory and auto-increment
                context.mem[context.mem_address] = i2c_read_byte_raw(i2c);
                context.mem_address = (context.mem_address + 1) % I2C_MEM_SIZE;
            }
            break;

        case I2C_SLAVE_REQUEST: // Master is requesting data from the Pico
            i2c_write_byte_raw(i2c, context.mem[context.mem_address]);
            context.mem_address = (context.mem_address + 1) % I2C_MEM_SIZE;
            break;

        case I2C_SLAVE_FINISH: // Master sent a STOP or repeated START condition
            context.mem_address_written = false;
            break;

        default:
            break;
    }
}

uint32_t watchdog_time = 0;

int main()
{
    stdio_init_all();

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    gpio_init(PIN_CTRL_SDA);
    gpio_set_function(PIN_CTRL_SDA, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_CTRL_SDA);

    gpio_init(PIN_CTRL_SCL);
    gpio_set_function(PIN_CTRL_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_CTRL_SCL);

    context.mem[(uint8_t)KickerReg::WhoAmI] = KICKER_WHO_AM_I;
    kicker_status_t status = {(uint8_t)100, BallSense::Triggered, KickerError::None};
    memcpy(context.mem + (uint8_t)KICKER_REG_STATUS, &status, sizeof(status));

    i2c_init(CTRL_I2C, CTRL_I2C_FREQ);
    i2c_slave_init(CTRL_I2C, KICKER_I2C_ADDRESS, &i2c_slave_handler);

    sleep_ms(1000);
    watchdog_time = to_ms_since_boot(get_absolute_time());

    while (true) {
        uint32_t t = to_ms_since_boot(get_absolute_time());
        kicker_command_t cmd;
        memcpy(&cmd, context.mem + (uint8_t)KICKER_REG_COMMAND, sizeof(cmd));
        if (cmd.watchdog == KICKER_WHO_AM_I) {
            context.mem[(uint8_t)KickerReg::Watchdog] = 0;
            watchdog_time = t;

            printf("SM: %s | TM: %s | Kick Str: %d | Charge Allowed?: %d\n", shootmode_to_str(cmd.sm), triggermode_to_str(cmd.tm), cmd.kick_str, (uint8_t)cmd.charge);
        }

        if (t - watchdog_time > WATCHDOG_TIMEOUT_MS) {
            printf("Am dead :P\n");
            gpio_put(PICO_DEFAULT_LED_PIN, 0);
        } else {
            gpio_put(PICO_DEFAULT_LED_PIN, 1);
        }

        sleep_ms(10);
    }
}


