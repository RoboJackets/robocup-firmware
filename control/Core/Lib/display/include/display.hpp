#pragma once

#include <string.h>
#include <stdio.h>

#include "i2c.h"
#include "u8g2.h"
#include "FreeRTOS.h"
#include "task.h"

// Offset present in SH1106 display buffers (set to 0 for SSD1306 displays)
#define SH1106_COL_OFFSET 2
// Width of display in pixels
#define DISPLAY_WIDTH 128
// Height of display in pixels
#define DISPLAY_HEIGHT 64
// Draw height of the header/body division line
#define DISPLAY_HEADER_Y 15

class Display {
public:

/**
 * Initializes and clears the display
 */
void begin(void);

/**
 * Applies the default draw and text characteristics
 */
void set_defaults(void);

/**
 * Sends the current buffer to the display
 * 
 * @return 0 on success, -1 on send fail
 */
int send_buffer(void);

/**
 * Clears the current display buffer
 * 
 * @note Call before starting a new screen
 */
void clear_buffer(void);

/**
 * Simple "Hello World" display test
 * 
 * @note Prints send time of the buffer
 */
void test(void);

private:
    u8g2_t _u8g2;
};