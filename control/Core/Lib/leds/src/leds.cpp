#include "leds.hpp"

LEDs::LEDs(SPI_HandleTypeDef* spi_bus) :
    _spi(spi_bus) {}

int LEDs::begin(void) {
    memset(_frame, 0, sizeof(_frame));
    // Add 0b111 header bits
    for (uint8_t i = 0; i < LEDS_NUM_LEDS; i++) {
        _frame[4 + i * 4] = 0xE0;
    }

    return LEDs::send_frame();
}

int LEDs::write(uint8_t led, uint32_t color, uint8_t brightness) {
    if (led >= LEDS_NUM_LEDS) return -1;
    if (brightness > LEDS_MAX_BRIGHTNESS) brightness = LEDS_MAX_BRIGHTNESS;

    _frame[led * 4 + 4] = 0xE0 | brightness;
    _frame[led * 4 + 5] = color & 0xFF;
    _frame[led * 4 + 6] = (color >> 8) & 0xFF;
    _frame[led * 4 + 7] = (color >> 16) & 0xFF;

    return LEDs::send_frame();
}

int LEDs::write(uint32_t color, uint8_t brightness) {
    if (brightness > LEDS_MAX_BRIGHTNESS) brightness = LEDS_MAX_BRIGHTNESS;
    for (size_t i = 0; i < LEDS_NUM_LEDS; i++) {
        _frame[i * 4 + 4] = 0xE0 | brightness;
        _frame[i * 4 + 5] = color & 0xFF;
        _frame[i * 4 + 6] = (color >> 8) & 0xFF;
        _frame[i * 4 + 7] = (color >> 16) & 0xFF;
    }
    
    return LEDs::send_frame();
}

int LEDs::write(Team team, uint8_t id) {
    if (id > 15) return -1;
    // Ring LEDs (0-3)
    for (size_t i = 0; i < 4; i++) {
        _frame[i * 4 + 4] = 0xE0 | 1;
        _frame[i * 4 + 5] = team_colors[id][i] & 0xFF;
        _frame[i * 4 + 6] = (team_colors[id][i] >> 8) & 0xFF;
        _frame[i * 4 + 7] = (team_colors[id][i] >> 16) & 0xFF;
    }
    // Center LED (4)
    uint32_t c = (team == Team::Blue ? LEDS_BLUE : LEDS_YELLOW);
    _frame[4 * 4 + 4] = 0xE0 | 1;
    _frame[4 * 4 + 5] = c & 0xFF;
    _frame[4 * 4 + 6] = (c >> 8) & 0xFF;
    _frame[4 * 4 + 7] = (c >> 16) & 0xFF;

    return LEDs::send_frame();
}

int LEDs::send_frame(void) {
    if (HAL_SPI_Transmit(_spi, _frame, sizeof(_frame), LEDS_SPI_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}