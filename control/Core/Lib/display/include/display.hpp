#pragma once

#include <string.h>
#include <stdio.h>

#include "i2c.h"
#include "u8g2.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "graphics.hpp"
#include "types.hpp"
#include "i2c_kicker.hpp"
#include "spi_motors.hpp"

// Offset present in SH1106 display buffers (set to 0 for SSD1306 displays)
#define SH1106_COL_OFFSET 2
// Width of display in pixels
#define DISPLAY_WIDTH 128
// Height of display in pixels
#define DISPLAY_HEIGHT 64
// Draw height of the header/body division line
#define DISPLAY_HEADER_Y 15
// Number of cyclable windows
#define DISPLAY_WINDOWS 7

// All available windows for display
enum class Window : int8_t {
    RobotStatus = 0,
    KickerStatus = 1,
    Motor0 = 2,
    Motor1 = 3,
    Motor2 = 4,
    Motor3 = 5,
    Dribbler = 6,
};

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

/**
 * Updates stored robot status
 * 
 * @param robot_status new robot status
 */
void update_info(robot_status_t robot_status);

/**
 * Updates stored kicker status
 * 
 * @param kicker_status new kicker status
 */
void update_info(kicker_status_t kicker_status);

/**
 * Updates stored motor status for a select motor
 * 
 * @param motor_status new motor status
 * @param motor which motor to update
 */
void update_info(motor_status_t motor_status, uint8_t motor);

/**
 * Draws a battery graphic to buffer
 * 
 * @param x left most pixel
 * @param y top most pixel
 * @param percent battery percent (0 - 100)
 */
void draw_battery(uint8_t x, uint8_t y, uint8_t percent);

/**
 * Draws header info to buffer
 */
void draw_header(void);

/**
 * Draws RobotStatus window to buffer
 */
void draw_rs(void);

/**
 * Draws KickerStatus window to buffer
 */
void draw_ks(void);

/**
 * Draws Motor window for selected motor to buffer
 * 
 * @param motor motor to display
 */
void draw_ms(uint8_t motor);

/**
 * Draws currently selected window to buffer
 */
void draw_window(void);

/**
 * Increments window index
 */
void next_window(void);

/**
 * Decrements window index
 */
void prev_window(void);

private:
    u8g2_t _u8g2;
    bool _rdy = false;
    SemaphoreHandle_t _lock;
    Window _window = Window::RobotStatus;
    robot_status_t _rs;
    kicker_status_t _ks;
    motor_status_t _ms[5];
};