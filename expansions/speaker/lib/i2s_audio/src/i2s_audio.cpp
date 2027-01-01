#include "i2s_audio.hpp"

I2S_Player* I2S_Player::_inst = nullptr;

// Read a little endian 32b number from byte buffer
static inline uint32_t rd_le32(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | ((uint32_t)p[3] << 24);
}

// Read a little endian 16b number from byte buffer
static inline uint16_t rd_le16(const uint8_t *p) {
    return ((uint16_t) p[0] | p[1] << 8);
}

I2S_Player::I2S_Player(uint8_t din_pin, uint8_t bclk_pin) :
    _din(din_pin), _bclk(bclk_pin) {
        _inst = this;
    }

void I2S_Player::begin(void) {
    // 0. Clear buffers
    I2S_Player::flush();

    // 1. Load and configure PIO
    uint offset = pio_add_program(_pio_inst, &audio_i2s_program);
    pio_sm_config c = audio_i2s_program_get_default_config(offset);

    sm_config_set_out_pins(&c, _din, 1);
    sm_config_set_sideset_pins(&c, _bclk); // bclk_pin and bclk_pin + 1 (LRCLK)
    sm_config_set_out_shift(&c, false, true, 32); // MSB first, autopull at 32 bits
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX); // 8-word deep TX FIFO

    pio_gpio_init(_pio_inst, _din);
    pio_gpio_init(_pio_inst, _bclk);
    pio_gpio_init(_pio_inst, _bclk + 1);
    pio_sm_set_consecutive_pindirs(_pio_inst, _sm, _din, 1, true);
    pio_sm_set_consecutive_pindirs(_pio_inst, _sm, _bclk, 2, true);

    pio_sm_init(_pio_inst, _sm, offset + audio_i2s_offset_entry_point, &c);

    I2S_Player::set_sample_rate(_rate);

    // 2. Claim two DMA channels
    _dma_chan_a = dma_claim_unused_channel(true);
    _dma_chan_b = dma_claim_unused_channel(true);

    // Configure Channel A -> chains to Channel B
    dma_channel_config cfg_a = dma_channel_get_default_config(_dma_chan_a);
    channel_config_set_transfer_data_size(&cfg_a, DMA_SIZE_32);
    channel_config_set_read_increment(&cfg_a, true);
    channel_config_set_write_increment(&cfg_a, false);
    channel_config_set_dreq(&cfg_a, pio_get_dreq(_pio_inst, _sm, true));
    channel_config_set_chain_to(&cfg_a, _dma_chan_b);

    dma_channel_configure(
        _dma_chan_a, &cfg_a,
        &_pio_inst->txf[_sm],  // Destination: PIO TX FIFO
        _buf_a,          // Source: Buffer A
        AUDIO_BUFFER_SIZE, // Number of 32-bit transfers
        false           // Do not start yet
    );

    // Configure Channel B -> chains back to Channel A
    dma_channel_config cfg_b = dma_channel_get_default_config(_dma_chan_b);
    channel_config_set_transfer_data_size(&cfg_b, DMA_SIZE_32);
    channel_config_set_read_increment(&cfg_b, true);
    channel_config_set_write_increment(&cfg_b, false);
    channel_config_set_dreq(&cfg_b, pio_get_dreq(_pio_inst, _sm, true));
    channel_config_set_chain_to(&cfg_b, _dma_chan_a);

    dma_channel_configure(
        _dma_chan_b, &cfg_b,
        &_pio_inst->txf[_sm],
        _buf_b,
        AUDIO_BUFFER_SIZE,
        false
    );

    // 3. Enable IRQ0 for both channels
    dma_channel_set_irq0_enabled(_dma_chan_a, true);
    dma_channel_set_irq0_enabled(_dma_chan_b, true);
    irq_set_exclusive_handler(DMA_IRQ_0, &I2S_Player::irq_wrapper);
    irq_set_enabled(DMA_IRQ_0, true);

    // 4. Start PIO and trigger Channel A
    pio_sm_set_enabled(_pio_inst, _sm, true);
    dma_channel_start(_dma_chan_a);
}

void I2S_Player::irq_wrapper(void) {
    if (_inst != nullptr) {
        _inst->dma_irq_handler();
    }
}

void I2S_Player::dma_irq_handler(void) {
    if (dma_hw->ints0 & (1u << _dma_chan_a)) {
        dma_hw->ints0 = (1u << _dma_chan_a);

        dma_channel_set_read_addr(_dma_chan_a, _buf_a, false);
        dma_channel_set_trans_count(_dma_chan_a, AUDIO_BUFFER_SIZE, false);

        _fill_buf_a = true;
    }
    if (dma_hw->ints0 & (1u << _dma_chan_b)) {
        dma_hw->ints0 = (1u << _dma_chan_b);

        dma_channel_set_read_addr(_dma_chan_b, _buf_b, false);
        dma_channel_set_trans_count(_dma_chan_b, AUDIO_BUFFER_SIZE, false);

        _fill_buf_b = true;
    }
}

void I2S_Player::set_sample_rate(uint32_t hz) {
    // 2 PIO cycles per BCLK, 32 BCLKs per frame
    float div = (float)clock_get_hz(clk_sys) / ((float)hz * 128.0f);
    pio_sm_set_clkdiv(_pio_inst, _sm, div);
}

void I2S_Player::flush(void) {
    memset(&_buf_a, 0, sizeof(_buf_a));
    memset(&_buf_b, 0, sizeof(_buf_b));
}

int I2S_Player::play(void) {
    int r = I2S_Player::service_buffer(_buf_a, &_fill_buf_a);
    if (r != 0) return r;
    return I2S_Player::service_buffer(_buf_b, &_fill_buf_b);
}

int I2S_Player::close(void) {
    if (!_file_open || f_close(&_file) != FR_OK) return -1;
    return 0;
}

int I2S_Player::load(const char* path) {
    // Attempt to open file
    if (f_open(&_file, path, FA_READ) != FR_OK) {
        f_close(&_file);
        return -1;
    }
    // Attempt to load wav
    int r = I2S_Player::parse_wav();
    if (r != 0) {
        f_close(&_file);
        return r;
    }

    // Set new rate
    I2S_Player::set_sample_rate(_rate);

    // Reset other data
    _eof = false;
    _tail = 0;
    _fill_buf_a = false;
    _fill_buf_b = false;
    _file_open = true;
    return 0;
}

int I2S_Player::parse_wav(void) {
    uint8_t h[12];
    UINT br;
    
    if (f_read(&_file, h, 12, &br) != FR_OK || br != 12 ||
        memcmp(h, "RIFF", 4) != 0 || memcmp(h + 8, "WAVE", 4) != 0) return -2;

    bool have_fmt = false;
    _rate = _remaining = _chans = 0;
    for (;;) {
        uint8_t ch[8];
        if (f_read(&_file, ch, 8, &br) != FR_OK || br != 8) return -3;
        uint32_t size = rd_le32(ch + 4);

        if (memcmp(ch, "fmt ", 4) == 0) {
            uint8_t f[16];
            if (size < 16 || f_read(&_file, f, 16, &br) != FR_OK || br != 16) return -4;
            uint16_t tag = rd_le16(f);
            _chans    = rd_le16(f + 2);
            _rate        = rd_le32(f + 4);
            uint16_t bits = rd_le16(f + 14);
            if ((tag != 1 && tag != 0xFFFE) || bits != 16 ||
                (_chans != 1 && _chans != 2) || _rate < 8000 || _rate > 96000) return -5;
            have_fmt = true;
            if (f_lseek(&_file, f_tell(&_file) + (size - 16) + (size & 1)) != FR_OK) return -3;
        } else if (memcmp(ch, "data", 4) == 0) {
            if (!have_fmt) return -6;
            uint32_t avail = f_size(&_file) - f_tell(&_file);
            _remaining = (size > avail) ? avail : size;   // also stops at trailing chunks
            return 0;
        } else {
            if (f_lseek(&_file, f_tell(&_file) + size + (size & 1)) != FR_OK) return -3;
        }
    }
}

int I2S_Player::service_buffer(uint32_t* buf, volatile bool* flag) {
    if (!*flag) return 0;
    *flag = false;
    if (_eof) {
        memset(buf, 0, AUDIO_BUFFER_SIZE * sizeof(uint32_t));
        return (--_tail <= 0) ? 1 : 0;
    }

    return I2S_Player::fill_buffer(buf);
}

int I2S_Player::fill_buffer(uint32_t* buf) {
    static int16_t pcm_buf[AUDIO_BUFFER_SIZE * 2];
    memset(pcm_buf, 0, sizeof(pcm_buf));

    const uint32_t frame_bytes = _chans * 2;
    uint32_t want = AUDIO_BUFFER_SIZE * frame_bytes;
    if (want > _remaining) want = _remaining;
    UINT br = 0;

    if (want > 0) {
        if (f_read(&_file, pcm_buf, want, &br) != FR_OK) return -1;
    }
    // Remove claimed bytes from expected total
    _remaining -= br;

    // Shorted file
    if (br < want) _remaining = 0;

    if (_remaining == 0) {
        _eof = true;
        _tail = 2;
    }

    int32_t gain_q15 = (int32_t)((_vol << 15) / MAX_VOLUME);

    memset(buf, 0, AUDIO_BUFFER_SIZE * sizeof(uint32_t));
    const int ch = _chans;
    size_t frames_read = br / frame_bytes;

    for (size_t i = 0; i < frames_read; i++) {
        int32_t l = pcm_buf[i * ch];
        int32_t r = (ch == 2) ? pcm_buf[i * 2 + 1] : l;
        l = (l * gain_q15) >> 15;
        r = (r * gain_q15) >> 15;
        buf[i] = ((uint32_t)(uint16_t)(int16_t)l << 16) | (uint16_t)(int16_t)r;
    }
    return 0;
}

bool I2S_Player::need_servicing(void) {
    return _fill_buf_a || _fill_buf_b;
}

void I2S_Player::set_volume(uint8_t vol) {
    _vol = (vol > MAX_VOLUME) ? MAX_VOLUME : vol;
}