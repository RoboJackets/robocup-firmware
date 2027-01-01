#pragma once

#include <cstring>
#include "pico/stdlib.h"

#include "ff.h"
#include "f_util.h"

#define EYE_HEADER 8
#define EYE_FRAME_BYTES 1024

class EYE_Player {
public:
    int load(const char* path);
    int close(void);
    int step(uint8_t* buf);
    uint16_t get_delay(void);
private:
    FIL _file;
    bool _file_open = false;
    uint16_t _frames = 0;
    uint16_t _delay_ms = 0;
    uint16_t _idx = 0;
};