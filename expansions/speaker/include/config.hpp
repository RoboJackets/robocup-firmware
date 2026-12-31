#pragma once

#define DEBUG 1

// MP3 only needs <192kbs so this is just to flex
#define SD_BAUD_RATE_HZ (125 * 1000 * 1000 / 4)

#define I2C_MEM_SIZE 128


// Preamble to track file paths
#define TRACK_PATH_START "audio/"
// End of track file paths
#define TRACK_PATH_END ".wav"