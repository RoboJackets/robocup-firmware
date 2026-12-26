#pragma once

#include <stdint.h>
#include <string.h>
#include "spi.h"
#include "types.hpp"

// Number of LEDs
#define LEDS_NUM_LEDS 5
// Number of end bytes needed for SPI
#define LEDS_END_BYTES (4 + (LEDS_NUM_LEDS + 15) / 16)
// Max LED brightness
#define LEDS_MAX_BRIGHTNESS 31
// Timeout for LED SPI communication
#define LEDS_SPI_TIMEOUT_MS 50

#define LEDS_RED 0xFF0000
#define LEDS_GREEN 0x00FF00
#define LEDS_BLUE 0x0000FF
#define LEDS_WHITE 0xFFFFFF
#define LEDS_BLACK 0x000000
#define LEDS_YELLOW LEDS_RED | LEDS_GREEN
#define LEDS_PURPLE LEDS_RED | LEDS_BLUE

#define P LEDS_PURPLE
#define G LEDS_GREEN

/*
     LED ORDER
    3         0
         4
     2       1
    
*/

// ID to color conversion table
const uint32_t team_colors[16][4] = {
//   LED0 LED1 LED2 LED3
    {P,   P,   G,   P},  // ID 0
    {P,   P,   G,   G},  // ID 1
    {G,   P,   G,   G},  // ID 2
    {G,   P,   G,   P},  // ID 3
    {P,   G,   P,   P},  // ID 4
    {P,   G,   P,   G},  // ID 5
    {G,   G,   P,   G},  // ID 6
    {G,   G,   P,   P},  // ID 7
    {G,   G,   G,   G},  // ID 8
    {P,   P,   P,   P},  // ID 9
    {P,   G,   G,   P},  // ID 10
    {G,   P,   P,   G},  // ID 11
    {P,   G,   G,   G},  // ID 12
    {P,   P,   P,   G},  // ID 13
    {G,   G,   G,   P},  // ID 14
    {G,   P,   P,   P},  // ID 15
};

#undef P
#undef G

class LEDs {
public:
    /**
     * LEDs constructor
     * 
     * @param spi_bus spi bus
     */
    LEDs(SPI_HandleTypeDef* spi_bus);

    /**
     * Initializes and clears LEDs
     * 
     * @return 0 on success, -1 on failure
     */
    int begin(void);

    /**
     * Writes color and brightness to one LED
     * 
     * @param led LED to write to
     * @param color 8 bit RGB color
     * @param brightness LED brightness 0-31
     * 
     * @return 0 on success, -1 on failure
     */
    int write(uint8_t led, uint32_t color, uint8_t brightness);

    /**
     * Writes color and brightness to all LEDs
     * 
     * @param color 8 bit RGB color
     * @param brightness LED brightness 0-31
     * 
     * @return 0 on success, -1 on failure
     */
    int write(uint32_t color, uint8_t brightness);

    /**
     * Writes corresponding team/id colors to all LEDs
     * 
     * @param team robot team
     * @param id robot id
     * 
     * @return 0 on success, -1 on failure
     */
    int write(Team team, uint8_t id);

private:
    int send_frame(void);

    SPI_HandleTypeDef* _spi;
    uint8_t _frame[4 + 4 * LEDS_NUM_LEDS + LEDS_END_BYTES];
};