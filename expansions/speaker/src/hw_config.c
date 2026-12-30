/* hw_config.c - tells the no-OS-FatFs library how the SD card is wired */

#include "hw_config.h"
#include "pins.hpp"
#include "config.hpp"

static spi_t spi = {
    .hw_inst   = spi0,
    .miso_gpio = PIN_SD_DO,
    .mosi_gpio = PIN_SD_DI,
    .sck_gpio  = PIN_SD_SCK,
    .baud_rate = SD_BAUD_RATE_HZ,
};

static sd_spi_if_t spi_if = {
    .spi     = &spi,
    .ss_gpio = PIN_SD_CS,
};

static sd_card_t sd_card = {
    .type      = SD_IF_SPI,
    .spi_if_p  = &spi_if,
};

size_t sd_get_num() { return 1; }

sd_card_t *sd_get_by_num(size_t num) {
    return (0 == num) ? &sd_card : NULL;
}
