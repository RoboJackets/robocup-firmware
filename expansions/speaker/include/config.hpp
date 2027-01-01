#pragma once

#define DEBUG 1

#define BTN_DEBOUNCE_MS 200

// MP3 only needs <192kbs so this is just to flex
#define SD_BAUD_RATE_HZ (125 * 1000 * 1000 / 4)

#define I2C_MEM_SIZE 128
#define I2C_CTRL_FREQ_HZ 400 * 1000

#define EYES_I2C_FREQ_HZ 1000 * 1000

#define DEFAULT_VOLUME 10
// Preamble to track file paths
#define TRACK_PATH_START "audio/"
// End of track file paths
#define TRACK_PATH_END ".wav"
// Preamble to animation file paths
#define ANIM_PATH_START "graphics/"
// End of animation file paths
#define ANIM_PATH_END ".eye"