#pragma once

#include "i2c_speaker.hpp"
#include "i2c.h"

#include "FreeRTOS.h"
#include "task.h"

// Timeout to use for I2C communications
#define SPEAKER_I2C_TIMEOUT_MS 100

class Speaker {
public:
    /**
     * Speaker constructor
     * 
     * @param i2c_bus i2c bus to use
     * @param address i2c address of speaker
     */
    Speaker(I2C_HandleTypeDef* i2c_bus, uint8_t address);

    /**
     * Intializes speaker communications
     * 
     * @return 0 on success, -1 on failure
     */
    int begin(void);

    /**
     * Sets the volume level (0-20)
     * 
     * @param volume new volume
     * 
     * @return 0 on success, -1 on failure
     */
    int set_volume(uint8_t volume);

    /**
     * Stops current track and plays new track
     * 
     * @param track new track to play
     * 
     * @return 0 on success, -1 on failure
     */
    int play_track(uint16_t track);

    /**
     * Stops current animation and plays new animation
     * 
     * @param animation new animation to play
     * 
     * @return 0 on success, -1 on failure
     */
    int play_animation(uint16_t animation);
private:
    I2C_HandleTypeDef* _i2c;
    uint8_t _addr;
};