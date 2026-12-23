#include "display.hpp"

// U8G2 byte_cb overwrite for stm32
static uint8_t byte_cb(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    static uint8_t buf[32];
    static uint8_t len;

    switch (msg) {
    case U8X8_MSG_BYTE_INIT:
    case U8X8_MSG_BYTE_SET_DC:
        break;
    case U8X8_MSG_BYTE_START_TRANSFER:
        len = 0;
        break;
    case U8X8_MSG_BYTE_SEND:
        if (len + arg_int > sizeof(buf)) return 0;
        memcpy(&buf[len], arg_ptr, arg_int);
        len += arg_int;
        break;
    case U8X8_MSG_BYTE_END_TRANSFER:
        return HAL_I2C_Master_Transmit(&hi2c3, u8x8_GetI2CAddress(u8x8), buf, len, 100) == HAL_OK;
    default:
        return 0;
    }
    return 1;
}
// U8G2 gpio_and_delay_cb overwrite for stm32
static uint8_t gpio_and_delay_cb(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    (void)u8x8;
    (void)arg_ptr;
    // Only DELAY_MILLI is needed for our use cases
    if (msg == U8X8_MSG_DELAY_MILLI) {
        vTaskDelay(pdMS_TO_TICKS(arg_int) + 1);
    }
    return 1;
}

static inline int8_t circular_mod(int8_t n, int8_t i, int8_t max) {
    return ((n + i) % max + max) % max;
}

void Display::begin(void) {
    MX_I2C3_Init();

    _lock = xSemaphoreCreateMutex();

    memset((uint8_t*)&_rs, 0, sizeof(_rs));
    memset((uint8_t*)&_ks, 0, sizeof(_ks));
    memset((uint8_t*)&_ms, 0, sizeof(_ms));

    u8g2_Setup_sh1106_i2c_128x64_noname_f(&_u8g2, U8G2_R0, byte_cb, gpio_and_delay_cb);
    u8g2_InitDisplay(&_u8g2);
    u8g2_SetPowerSave(&_u8g2, 0);
    Display::set_defaults();

    _rdy = true;
}

void Display::set_defaults(void) {
    u8g2_SetFont(&_u8g2, u8g2_font_6x10_tr);
    u8g2_SetDrawColor(&_u8g2, 1);
    u8g2_SetFontMode(&_u8g2, 1);
}

int Display::send_buffer(void) {
    static uint8_t tx[7 + 128];

    const uint8_t *buf = u8g2_GetBufferPtr(&_u8g2);
    uint16_t addr = u8x8_GetI2CAddress(&(_u8g2.u8x8));
    uint8_t pages = u8g2_GetBufferTileHeight(&_u8g2);

    for (uint8_t page = 0; page < pages; page++) {
        tx[0] = 0x80; tx[1] = 0xB0 | page;
        tx[2] = 0x80; tx[3] = SH1106_COL_OFFSET & 0x0F;
        tx[4] = 0x80; tx[5] = 0x10 | (SH1106_COL_OFFSET >> 4);
        tx[6] = 0x40;
        memcpy(&tx[7], &buf[page * 128], 128);

        if (HAL_I2C_Master_Transmit(&hi2c3, addr, tx, sizeof(tx), 20) != HAL_OK) return -1;
    }
    return 0;
}

void Display::clear_buffer(void) {
    u8g2_ClearBuffer(&_u8g2);
}

void Display::test(void) {
    Display::set_defaults();
    u8g2_ClearBuffer(&_u8g2);
    u8g2_DrawStr(&_u8g2, 0, 10, "Hello World!");
    uint32_t t = HAL_GetTick();
    Display::send_buffer();
    printf("[DISPLAY] Send Time: %lu\n", HAL_GetTick() - t);
}

void Display::update_info(robot_status_t robot_status) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    _rs = robot_status;
    xSemaphoreGive(_lock);
}

void Display::update_info(kicker_status_t kicker_status) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    _ks = kicker_status;
    xSemaphoreGive(_lock);
}

void Display::update_info(motor_status_t motor_status, uint8_t motor) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    _ms[motor % 5] = motor_status;
    xSemaphoreGive(_lock);
}

void Display::draw_battery(uint8_t x, uint8_t y, uint8_t percent) {
    Display::set_defaults();
    if (percent > 100) {
        u8g2_DrawStr(&_u8g2, x, y + 6, "ERROR");
        return;
    }
    uint8_t level = 8 * percent / 100;
    u8g2_DrawXBMP(&_u8g2, x, y, 12, 6, battery_icon[level]);
    char buf[32];
    snprintf(buf, sizeof(buf), "%d%%", percent);
    u8g2_DrawStr(&_u8g2, x + 13, y + 6, buf);
}

void Display::draw_header(void) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    robot_status_t rs = _rs;
    xSemaphoreGive(_lock);


    Display::set_defaults();
    Display::draw_battery(0, 4, rs.battery_percent);
    
    char buf[32];
    snprintf(buf, sizeof(buf), "Team: %s ID: %d", (rs.team == Team::Blue ? "B" : "Y"), rs.id);
    u8g2_DrawStr(&_u8g2, 40, 10, buf);
    u8g2_DrawLine(&_u8g2, 0, DISPLAY_HEADER_Y - 1, DISPLAY_WIDTH, DISPLAY_HEADER_Y - 1);
}

void Display::draw_window(void) {
    switch (_window) {
        case Window::RobotStatus:
            draw_rs();
            break;
        case Window::KickerStatus:
            draw_ks();
            break;
        case Window::Motor0:
            draw_ms(0);
            break;
        case Window::Motor1:
            draw_ms(1);
            break;
        case Window::Motor2:
            draw_ms(2);
            break;
        case Window::Motor3:
            draw_ms(3);
            break;
        case Window::Dribbler:
            draw_ms(4);
            break;
        default:
            draw_rs();
    }
}

void Display::next_window(void) {
    // Atomic write
    _window = static_cast<Window>(circular_mod((int8_t)_window, 1, DISPLAY_WINDOWS));
}

void Display::prev_window(void) {
    // Atomic write
    _window = static_cast<Window>(circular_mod((int8_t)_window, -1, DISPLAY_WINDOWS));
}

void Display::draw_rs(void) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    robot_status_t rs = _rs;
    kicker_status_t ks = _ks;
    xSemaphoreGive(_lock);

    Display::set_defaults();
    char buf[32];
    // TEMP radio overwrite till radio driver written
    snprintf(buf, sizeof(buf), "Radio: %s SR: %d%%", "DEAD", 56);
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 8, buf);
    snprintf(buf, sizeof(buf), "Kicker: %s V: %dv", (rs.kick_healthy ? "GOOD" : "DEAD"), ks.voltage);
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 16, buf);
    snprintf(buf, sizeof(buf), "Kicking: %s", (rs.kick_status ? "RDY" : "NOT"));
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 24, buf);
    uint32_t now = HAL_GetTick();
    snprintf(buf, sizeof(buf), "Uptime: %ldh %ldm %lds", now / 3600000, (now % 3600000) / 60000, (now % 60000) / 1000);
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 32, buf);
}

void Display::draw_ks(void) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    kicker_status_t ks = _ks;
    xSemaphoreGive(_lock);

    Display::set_defaults();
    char buf[32];

    snprintf(buf, sizeof(buf), "Error: %0x", (uint8_t)ks.error);
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 10, buf);
    snprintf(buf, sizeof(buf), "Ball: %s", (ks.bs == BallSense::Triggered ? "TRIG" : "NONE"));
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 22, buf);
    snprintf(buf, sizeof(buf), "Voltage: %dv", ks.voltage);
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 34, buf);

    u8g2_DrawStr(&_u8g2, 74, DISPLAY_HEADER_Y + 8, "200v");
    u8g2_DrawStr(&_u8g2, 86, DISPLAY_HEADER_Y + 48, "0v");
    u8g2_DrawBox(&_u8g2, 99, DISPLAY_HEADER_Y + 4, 21, 45);
    u8g2_SetDrawColor(&_u8g2, 0);
    uint8_t empty = (200 - ks.voltage) * 44 / 200;
    u8g2_DrawBox(&_u8g2, 100, DISPLAY_HEADER_Y + 5, 19, empty);
}

void Display::draw_ms(uint8_t motor) {
    if (!_rdy) return;
    xSemaphoreTake(_lock, portMAX_DELAY);
    robot_status_t rs = _rs;
    xSemaphoreGive(_lock);

    Display::set_defaults();
    char buf[32];

    snprintf(buf, sizeof(buf), "Motor: %d", motor);
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 10, buf);
    snprintf(buf, sizeof(buf), "Error: %s", ((rs.motor_errors >> motor) & 0b1) ? "Y" : "N");
    u8g2_DrawStr(&_u8g2, 0, DISPLAY_HEADER_Y + 22, buf);
}