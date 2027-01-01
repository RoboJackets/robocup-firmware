#pragma once

// Set to 1 to enable debug info, 0 to disable
#define DEBUG 1
// Time delay following press to allow new reading
#define BTN_DEBOUNCE_MS 200

// MP3 only needs <192kbs so this is just to flex
#define SD_BAUD_RATE_HZ (125 * 1000 * 1000 / 4)

// Memory space of control I2C interface (bytes)
#define I2C_MEM_SIZE 128
// Filler
#define I2C_CTRL_FREQ_HZ 400 * 1000
// Communication rate with eye displays
#define EYES_I2C_FREQ_HZ 1000 * 1000

// Volume set on startup if no config
#define DEFAULT_VOLUME 10
// Preamble to track file paths
#define TRACK_PATH_START "audio/"
// End of track file paths
#define TRACK_PATH_END ".wav"
// Preamble to animation file paths
#define ANIM_PATH_START "graphics/"
// End of animation file paths
#define ANIM_PATH_END ".eye"