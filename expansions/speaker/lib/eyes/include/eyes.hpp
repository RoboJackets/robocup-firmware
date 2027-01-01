#pragma once

#include <cstring>
#include "pico/stdlib.h"

#include "ff.h"
#include "f_util.h"

// Size of EYE file header (bytes)
#define EYE_HEADER 8
// Size of screen buffer (bytes)
#define EYE_FRAME_BYTES 1024

class EYE_Player {
public:
    /**
     * Loads new eye file from path and prepares to play
     * 
     * @param path .eye file path
     * 
     * @return 0 on success
     */
    int load(const char* path);

    /**
     * Closes current eye file
     * 
     * @return 0 on success
     */
    int close(void);

    /**
     * Fills the provided buffer with the next animation frame
     * 
     * @param buf pointer to a buffer of size `EYE_FRAME_BYTES`
     * 
     * @return 0 on success
     * 
     * @note intended to be given a u8g2 buffer ptr
     */
    int step(uint8_t* buf);

    /**
     * Returns the needed delay between animation frames
     * 
     * @return delay in ms
     */
    uint16_t get_delay(void);
private:
    FIL _file;
    bool _file_open = false;
    uint16_t _frames = 0;
    uint16_t _delay_ms = 0;
    uint16_t _idx = 0;
};