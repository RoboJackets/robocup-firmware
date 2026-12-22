#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/spi.h"

#include "spi_motors.hpp"

#define PIN_CTRL_RX 0
#define PIN_CTRL_CSn 1
#define PIN_CTRL_SCK 2
#define PIN_CTRL_TX 3

#define CTRL_SPI spi0

#define WATCHDOG_TIMEOUT_MS 1000

uint32_t watchdog = 0;
volatile bool watchdog_set = false;
volatile int32_t velocity = 0;


void core1_entry() {

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    while (true) {
        uint32_t t = to_ms_since_boot(get_absolute_time());
        if (watchdog_set) {
            watchdog_set = false;
            watchdog = t;
            printf("Velocity: %ld\n", velocity);
        }

        if (t - watchdog > WATCHDOG_TIMEOUT_MS) {
            gpio_put(PICO_DEFAULT_LED_PIN, 0);
        } else {
            gpio_put(PICO_DEFAULT_LED_PIN, 1);
        }

        sleep_ms(1);
    }
}

int main()
{
    stdio_init_all();

    multicore_launch_core1(core1_entry);

    spi_init(CTRL_SPI, 1000 * 1000);
    spi_set_slave(CTRL_SPI, true);
    spi_set_format(CTRL_SPI, 8, SPI_CPOL_0, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(PIN_CTRL_RX, GPIO_FUNC_SPI);
    gpio_set_function(PIN_CTRL_CSn,   GPIO_FUNC_SPI);
    gpio_set_function(PIN_CTRL_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(PIN_CTRL_TX, GPIO_FUNC_SPI);

    motor_status_t status;
    status.velocity = 1738;
    status.magic = MOTOR_STATUS_MAGIC;

    watchdog_set = true;

    while (true) {
        motor_command_t cmd;
        uint8_t br = spi_write_read_blocking(CTRL_SPI, (uint8_t*)&status, (uint8_t*)&cmd, sizeof(cmd));
        if (br == sizeof(cmd) && cmd.magic == MOTOR_COMMAND_MAGIC) {
            watchdog_set = true;
            velocity = cmd.velocity;
        }
    }
}
