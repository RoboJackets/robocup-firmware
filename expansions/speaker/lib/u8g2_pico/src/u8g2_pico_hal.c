// u8g2_pico_hal.c
#include <string.h>
#include "u8g2_pico_hal.h"
#include "pico/stdlib.h"

// SH1106 RAM is 132 wide, panel starts at column 2. Use 0 for SSD1306
#define SH1106_COL_OFFSET 2   

static i2c_inst_t *s_i2c;

/**
 * select the i2c port for the display
 * 
 * @param i2c i2c port
 */
void u8g2_pico_set_i2c(i2c_inst_t *i2c) { s_i2c = i2c; }

/**
 * Custom buffer send command for 2x speedup
 * 
 * @param u8g2 display to send to
 * 
 * @return true if success, false otherwise
 */
bool u8g2_pico_send_buffer(u8g2_t *u8g2) {
    // 6 bytes of commands (3 x [0x80, cmd]) + 0x40 data control byte + 128 pixels
    static uint8_t tx[7 + 128];

    uint8_t *buf  = u8g2_GetBufferPtr(u8g2);
    uint8_t addr  = u8x8_GetI2CAddress(&u8g2->u8x8) >> 1;
    uint8_t pages = u8g2_GetBufferTileHeight(u8g2);   // 8 for a 128x64 display

    for (uint8_t page = 0; page < pages; page++) {
        tx[0] = 0x80; tx[1] = 0xB0 | page;                           // set page
        tx[2] = 0x80; tx[3] = SH1106_COL_OFFSET & 0x0F;              // column low nibble
        tx[4] = 0x80; tx[5] = 0x10 | (SH1106_COL_OFFSET >> 4);       // column high nibble
        tx[6] = 0x40;                                                // rest of transfer is data
        memcpy(&tx[7], &buf[page * 128], 128);

        if (i2c_write_blocking_until(s_i2c, addr, tx, sizeof(tx), false,
                                     make_timeout_time_ms(20)) != (int)sizeof(tx))
            return false;
    }
    return true;
}

// Override for pico functionality
uint8_t u8x8_byte_pico_hw_i2c(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    static uint8_t buf[32];
    static uint8_t len;

    switch (msg) {
    case U8X8_MSG_BYTE_START_TRANSFER:
        len = 0;
        break;
    case U8X8_MSG_BYTE_SEND: {
        uint8_t *data = (uint8_t *)arg_ptr;
        while (arg_int-- > 0 && len < sizeof(buf)) buf[len++] = *data++;
        break;
    }
    case U8X8_MSG_BYTE_END_TRANSFER:
        // u8g2 stores the address as 8-bit (7-bit << 1)
        i2c_write_blocking(s_i2c, u8x8_GetI2CAddress(u8x8) >> 1, buf, len, false);
        break;
    default:
        return 0;
    }
    return 1;
}

// Override for pico functionality
uint8_t u8x8_gpio_and_delay_pico(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    switch (msg) {
    case U8X8_MSG_GPIO_AND_DELAY_INIT:
        break;
    case U8X8_MSG_DELAY_MILLI:  sleep_ms(arg_int); break;
    case U8X8_MSG_DELAY_10MICRO: sleep_us(10 * arg_int); break;
    case U8X8_MSG_DELAY_100NANO: __asm volatile("nop"); break;
    case U8X8_MSG_GPIO_RESET:
        break;
    default:
        break;
    }
    return 1;
}