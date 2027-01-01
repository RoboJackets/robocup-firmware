#pragma once

#define SPK_I2C_ADDRESS 0x27

/* I2C Register Layout */
// Stores SPK_WHO_AM_I for connection test (R uint8_t)
#define SPK_REG_WHO_AM_I 0x00
// Stores current playing eye animation (R/W uint16_t)
#define SPK_REG_ANIM 0x02
// Stores currently playing track (R/W uint16_t)
#define SPK_REG_TRACK 0x4
// Stores track volume 0-20 (R/W uint8_t)
#define SPK_REG_VOLUME 0x8



// I2C Register Information
#define SPK_WHO_AM_I 0x88
// Stops audio playback when sent to SPK_REG_TRACK
#define SPK_STOP (uint16_t)0xFFFF