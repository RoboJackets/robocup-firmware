#pragma once

#include <string.h>

#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/clocks.h"
#include "audio_i2s.pio.h"

#include "ff.h"
#include "f_util.h"

// Size of DMA buffers (btyes)
#define AUDIO_BUFFER_SIZE 2048
// Maximum allowed volume
#define MAX_VOLUME 20

class I2S_Player {
public:
    I2S_Player(uint8_t din_pin, uint8_t bclk_pin);

    /**
     * Player initializer starts DMA engines
     */
    void begin(void);

    /**
     * Loads given file path as new wav file and prepares to play
     * 
     * @param path path to file
     * 
     * @return 0 on success
     * 
     * @note Accesses SD card
     */
    int load(const char* path);

    /**
     * Checks and fills DMA buffers if needed
     * 
     * @return 0 on success
     * 
     * @note Accesses SD card
     */
    int play(void);

    /**
     * Closes current wav file
     * 
     * @return 0 on success
     * 
     * @note Accesses SD card
     */
    int close(void);

    /**
     * Flushes DMA buffers immediately stopping audio
     */
    void flush(void);

    /**
     * Check for buffer needs
     * 
     * @return true if either buffer needs filled
     */
    bool need_servicing(void);

    /**
     * Sets the volume level
     * 
     * @param vol new volume
     */
    void set_volume(uint8_t vol);

private:
    void set_sample_rate(uint32_t hz);
    int fill_buffer(uint32_t* buf);
    int service_buffer(uint32_t* buf, volatile bool* flag);
    int parse_wav(void);

    static void __isr irq_wrapper(void);
    void dma_irq_handler(void);

    static I2S_Player* _inst;

    PIO _pio_inst = pio0;
    uint _sm = 0;
    uint8_t _din;
    uint8_t _bclk;
    int _dma_chan_a;
    int _dma_chan_b;
    FIL _file;
    bool _file_open = false;
    uint32_t _rate = 44100;
    uint8_t _vol = 15;
    uint16_t _chans = 2;
    uint32_t _remaining = 0;
    uint32_t _tail = 0;
    bool _eof = false;

    uint32_t _buf_a[AUDIO_BUFFER_SIZE];
    uint32_t _buf_b[AUDIO_BUFFER_SIZE];
    volatile bool _fill_buf_a = false;
    volatile bool _fill_buf_b = false;
};