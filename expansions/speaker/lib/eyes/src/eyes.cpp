#include "eyes.hpp"

int EYE_Player::load(const char* path) {
    if (_file_open && EYE_Player::close() != 0) return -1;
    if (f_open(&_file, path, FA_READ) != FR_OK) return -1;
    
    // Read header
    uint8_t hdr[EYE_HEADER];
    UINT br;
    if (f_read(&_file, hdr, EYE_HEADER, &br) != FR_OK || br != EYE_HEADER || memcmp(hdr, "EYE1", 4) != 0) {
        f_close(&_file);
        return -2;
    }
    // Extract info
    _frames = hdr[4] | (hdr[5] << 8);
    _delay_ms = hdr[6] | (hdr[7] << 8);
    _idx = 0;
    if (_frames == 0) {
        f_close(&_file);
        return -3;
    }
    _file_open = true;
    return 0;
}

int EYE_Player::close(void) {
    if (!_file_open || f_close(&_file) != FR_OK) return -1;
    _file_open = false;
    return 0;
}

int EYE_Player::step(uint8_t* buf) {
    // Loop by default
    if (_idx >= _frames) {
        if (f_lseek(&_file, EYE_HEADER) != FR_OK) return -1;
        _idx = 0;
    }
    UINT br;
    if (f_read(&_file, buf, EYE_FRAME_BYTES, &br) != FR_OK || br != EYE_FRAME_BYTES) return -1;
    _idx++;
    return 0;
}

uint16_t EYE_Player::get_delay(void) {
    return _delay_ms;
}