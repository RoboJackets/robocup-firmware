#pragma once

#include <stdint.h>

// Address of the speaker board
#define SPK_I2C_ADDRESS 0x27
// I2C Register Information
#define SPK_WHO_AM_I 0x88
// Stops audio/animation playback when sent to the corresponding reg
#define SPK_STOP (uint16_t)0xFFFF
// Maximum allowed volume
#define SPK_MAX_VOLUME 20

/* I2C Register Layout */
enum class SpeakerReg : uint8_t {
    // Stores SPK_WHO_AM_I for connection test (R uint8_t)
    WhoAmI = 0x00,
    // Stores SPK_WHO_AM_I for connection test (R uint8_t)
    Animation = 0x02,
    // Stores currently playing track (R/W uint16_t)
    Track = 0x04,
    // Stores track volume 0-20 (R/W uint8_t)
    Volume = 0x08,
};
