#include "speaker.hpp"

// I2C register information
struct i2c_mem_t {
    volatile uint8_t mem[I2C_MEM_SIZE];
    uint16_t mem_address;
    bool mem_address_written;
} context;

// Button state information
struct btn_t {
    // True if pressed (must set false to consume)
    volatile bool pressed = false;
    // Last press event time stamp (ms)
    volatile uint32_t last_pressed = 0;
} btn1, btn2;

// Mutex protecting SD card access
SemaphoreHandle_t sd_mutex;

static I2S_Player i2sp(PIN_DIN, PIN_BCLK);
static EYE_Player ep;

static u8g2_t leye;
static u8g2_t reye;

// Okish read for 16b register values
static inline uint16_t reg_read16(uint8_t reg) {
    return *(volatile uint16_t*) &(context.mem[reg]);
}

// Okish write for 16b register values
static inline void reg_write16(uint8_t reg, uint16_t data) {
    *(volatile uint16_t*) &context.mem[reg] = data;
}

// I2C Slave ISR
void __isr i2c_slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event) {
    switch (event) {
        case I2C_SLAVE_RECEIVE: // Master has written data to the Pico
            if (!context.mem_address_written) {
                // First byte sets the target register/memory address
                context.mem_address = i2c_read_byte_raw(i2c) % I2C_MEM_SIZE;
                context.mem_address_written = true;
            } else {
                // Subsequent bytes write into memory and auto-increment
                context.mem[context.mem_address] = i2c_read_byte_raw(i2c);
                context.mem_address = (context.mem_address + 1) % I2C_MEM_SIZE;
            }
            break;

        case I2C_SLAVE_REQUEST: // Master is requesting data from the Pico
            i2c_write_byte_raw(i2c, context.mem[context.mem_address]);
            context.mem_address = (context.mem_address + 1) % I2C_MEM_SIZE;
            break;

        case I2C_SLAVE_FINISH: // Master sent a STOP or repeated START condition
            context.mem_address_written = false;
            break;

        default:
            break;
    }
}

// Button ISR
void __isr gpio_callback(uint gpio, uint32_t events) {
    uint32_t t = to_ms_since_boot(get_absolute_time());
    if (gpio == PIN_BTN1 && (events & GPIO_IRQ_EDGE_FALL)) {
        if (t - btn1.last_pressed > BTN_DEBOUNCE_MS) {
            btn1.last_pressed = t;
            btn1.pressed = true;
        }
    }
    if (gpio == PIN_BTN2 && (events & GPIO_IRQ_EDGE_FALL)) {
        if (t - btn2.last_pressed > BTN_DEBOUNCE_MS) {
            btn2.last_pressed = t;
            btn2.pressed = true;
        }
    }
}

void TaskAUDIO(void* pvParameters) {
    uint16_t last_track = SPK_STOP;
    bool loaded = false;

    i2sp.begin();

    for (;;) {
        uint16_t new_track = reg_read16((uint8_t)SpeakerReg::Track);

        if (new_track != last_track) {
            if (loaded) {
                i2sp.flush();
                xSemaphoreTake(sd_mutex, portMAX_DELAY);
                i2sp.close();
                xSemaphoreGive(sd_mutex);
                loaded = false;
            }
            last_track = new_track;

            if (last_track == SPK_STOP) continue;

            char audio_path[64];
            snprintf(audio_path, sizeof(audio_path), "%s%d%s", TRACK_PATH_START, new_track, TRACK_PATH_END);
            if (DEBUG) printf("[AUDIO] Attempting to load %s\n", audio_path);

            xSemaphoreTake(sd_mutex, portMAX_DELAY);
            int r = i2sp.load(audio_path);
            xSemaphoreGive(sd_mutex);

            loaded = r == 0;

            if (DEBUG && !loaded) printf("[AUDIO] Failed to open (%d): %s\n", r, audio_path);
            if (DEBUG && loaded) printf("[AUDIO] Successfully opened: %s\n", audio_path);
        }

        if (!loaded) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        i2sp.set_volume(context.mem[(uint8_t)SpeakerReg::Volume]);

        xSemaphoreTake(sd_mutex, portMAX_DELAY);
        int status = i2sp.play();
        xSemaphoreGive(sd_mutex);

        if (status != 0) {
            if (DEBUG) printf(status < 0 ? "[AUDIO] Audio Play Error!\n" : "[AUDIO] Track %d complete!", last_track);
            i2sp.flush();
            xSemaphoreTake(sd_mutex, portMAX_DELAY);
            i2sp.close();
            xSemaphoreGive(sd_mutex);
            loaded = false;
            reg_write16((uint8_t)SpeakerReg::Track, SPK_STOP);
            continue;
        }

        if (!i2sp.need_servicing()) vTaskDelay(pdMS_TO_TICKS(2));
    }
}

void TaskEYES(void* pvParameters) {
    uint16_t last_anim = SPK_STOP;
    bool loaded = false;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        uint16_t new_anim = reg_read16((uint8_t)SpeakerReg::Animation);

        if (new_anim != last_anim) {
            if (loaded) {
                xSemaphoreTake(sd_mutex, portMAX_DELAY);
                ep.close();
                xSemaphoreGive(sd_mutex);
                loaded = false;
            }
            last_anim = new_anim;

            if (last_anim == SPK_STOP) continue;

            char anim_path[64];
            snprintf(anim_path, sizeof(anim_path), "%s%d%s", ANIM_PATH_START, new_anim, ANIM_PATH_END);
            if (DEBUG) printf("[EYES] Attempting to load %s\n", anim_path);

            xSemaphoreTake(sd_mutex, portMAX_DELAY);
            int r = ep.load(anim_path);
            xSemaphoreGive(sd_mutex);

            loaded = r == 0;

            if (DEBUG && !loaded) printf("[EYES] Failed to open (%d): %s\n", r, anim_path);
            if (DEBUG && loaded) printf("[EYES] Successfully opened: %s\n", anim_path);
        }

        if (!loaded) {
            u8g2_ClearDisplay(&leye);
            u8g2_ClearDisplay(&reye);
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        xSemaphoreTake(sd_mutex, portMAX_DELAY);
        int status = ep.step(u8g2_GetBufferPtr(&leye));
        xSemaphoreGive(sd_mutex);

        if (status != 0) {
            if (DEBUG) printf("[EYES] Animation Play Error!\n");
            xSemaphoreTake(sd_mutex, portMAX_DELAY);
            ep.close();
            xSemaphoreGive(sd_mutex);
            loaded = false;
            reg_write16((uint8_t)SpeakerReg::Animation, SPK_STOP);
            continue;
        }

        u8g2_pico_send_buffer(&leye);
        u8g2_pico_send_buffer(&reye);

        TickType_t period = pdMS_TO_TICKS(ep.get_delay());
        if (period == 0) period = 1;
        vTaskDelayUntil(&last_wake, period);
    }
}

void TaskBTNS(void* pvParameters) {
    uint16_t track_idx = 0;
    uint16_t anim_idx = 0;
    uint8_t mode = 0;

    for (;;) {
        if (btn1.pressed && btn2.pressed) {
            btn1.pressed = false;
            btn2.pressed = false;
            uint8_t new_mode = (mode + 1) % 3;
            if (DEBUG) printf("[BTNS] Both pressed (Mode %d -> %d)\n", mode, new_mode);
            mode = new_mode;
        }
        if (btn1.pressed) {
            btn1.pressed = false;
            switch (mode) {
                case 0:
                    track_idx++;
                    reg_write16((uint8_t)SpeakerReg::Track, track_idx);
                    if (DEBUG) printf("[BTNS] 1 Pressed (Track %d -> %d)\n", track_idx - 1, track_idx);
                    break;
                case 1:
                    anim_idx++;
                    reg_write16((uint8_t)SpeakerReg::Animation, anim_idx);
                    if (DEBUG) printf("[BTNS] 1 Pressed (Anim %d -> %d)\n", anim_idx - 1, anim_idx);
                    break;
                case 2:
                    uint8_t vol = context.mem[(uint8_t)SpeakerReg::Volume];
                    uint8_t new_vol = (vol < MAX_VOLUME ? vol + 1 : MAX_VOLUME);
                    context.mem[(uint8_t)SpeakerReg::Volume] = new_vol;
                    if (DEBUG) printf("[BTNS] 1 Pressed (Vol %d -> %d)\n", vol, new_vol);
                    break;
            }
        }
        if (btn2.pressed) {
            btn2.pressed = false;
            switch (mode) {
                case 0:
                    track_idx--;
                    reg_write16((uint8_t)SpeakerReg::Track, track_idx);
                    if (DEBUG) printf("[BTNS] 2 Pressed (Track %d -> %d)\n", track_idx + 1, track_idx);
                    break;
                case 1:
                    anim_idx--;
                    reg_write16((uint8_t)SpeakerReg::Animation, anim_idx);
                    if (DEBUG) printf("[BTNS] 2 Pressed (Anim %d -> %d)\n", anim_idx + 1, anim_idx);
                    break;
                case 2:
                    uint8_t vol = context.mem[(uint8_t)SpeakerReg::Volume];
                    uint8_t new_vol = (vol > 0 ? vol - 1 : 0);
                    context.mem[(uint8_t)SpeakerReg::Volume] = new_vol;
                    if (DEBUG) printf("[BTNS] 2 Pressed (Vol %d -> %d)\n", vol, new_vol);
                    break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(300));
    }
}

void speaker_init() {
    stdio_init_all();
    if (DEBUG) sleep_ms(5000);
    if (DEBUG) printf ("Hello World!\n");
    uint32_t t0 = to_ms_since_boot(get_absolute_time());

    /* Initialize Control I2C */
    gpio_init(PIN_CTRL_SDA);
    gpio_set_function(PIN_CTRL_SDA, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_CTRL_SDA);

    gpio_init(PIN_CTRL_SCL);
    gpio_set_function(PIN_CTRL_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_CTRL_SCL);

    // Clear I2C Space
    memset(&context, 0, sizeof(context));
    context.mem[(uint8_t)SpeakerReg::WhoAmI] = SPK_WHO_AM_I;
    context.mem[(uint8_t)SpeakerReg::Volume] = DEFAULT_VOLUME;
    reg_write16((uint8_t)SpeakerReg::Track, SPK_STOP);
    reg_write16((uint8_t)SpeakerReg::Animation, SPK_STOP);

    i2c_init(CTRL_I2C, I2C_CTRL_FREQ_HZ);
    i2c_slave_init(CTRL_I2C, SPK_I2C_ADDRESS, &i2c_slave_handler);
    if (DEBUG) printf("[INIT] Control I2C Ready\n");
    /* End Initialize Control I2C */

    /* Initialize Eyes */
    gpio_init(PIN_EYES_SDA);
    gpio_set_function(PIN_EYES_SDA, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_EYES_SDA);

    gpio_init(PIN_EYES_SCL);
    gpio_set_function(PIN_EYES_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_EYES_SCL);

    i2c_init(EYES_I2C, EYES_I2C_FREQ_HZ);

    u8g2_pico_set_i2c(EYES_I2C);
    // Await i2c startup
    sleep_ms(1);

    u8g2_Setup_sh1106_i2c_128x64_noname_f(&leye, U8G2_R0, u8x8_byte_pico_hw_i2c, u8x8_gpio_and_delay_pico);
    u8g2_SetI2CAddress(&leye.u8x8, 0x3C << 1);
    u8g2_InitDisplay(&leye);
    u8g2_SetPowerSave(&leye, 0);

    u8g2_Setup_sh1106_i2c_128x64_noname_f(&reye, U8G2_R0, u8x8_byte_pico_hw_i2c, u8x8_gpio_and_delay_pico);
    u8g2_SetI2CAddress(&reye.u8x8, 0x3D << 1);
    u8g2_InitDisplay(&reye);
    u8g2_SetPowerSave(&reye, 0);
    
    u8g2_ClearBuffer(&leye);
    u8g2_SetFont(&leye, u8g2_font_6x10_tf);
    u8g2_DrawStr(&leye, 0, 12, "Hello World!");
    uint32_t t1 = to_ms_since_boot(get_absolute_time());
    u8g2_pico_send_buffer(&leye);
    if (DEBUG) printf("[INIT] Standard Screen Write in: %lums\n", to_ms_since_boot(get_absolute_time()) - t1);

    u8g2_ClearBuffer(&reye);
    u8g2_SetFont(&reye, u8g2_font_6x10_tf);
    u8g2_DrawStr(&reye, 0, 12, "Hello World!");
    u8g2_pico_send_buffer(&reye);

    if (DEBUG) printf("[INIT] Eyes Ready\n");
    /* End Eyes Initialization */

    /* Initialize Speakers */
    gpio_init(PIN_SHUTDOWN);
    gpio_set_dir(PIN_SHUTDOWN, GPIO_OUT);
    gpio_put(PIN_SHUTDOWN, 0);
    /* End Initialize Speakers*/

    /* Initialize GP Buttons */
    gpio_init(PIN_BTN1);
    gpio_set_dir(PIN_BTN1, GPIO_IN);
    gpio_pull_up(PIN_BTN1);
    gpio_set_irq_enabled_with_callback(PIN_BTN1, GPIO_IRQ_EDGE_FALL, true, &gpio_callback);

    gpio_init(PIN_BTN2);
    gpio_set_dir(PIN_BTN2, GPIO_IN);
    gpio_pull_up(PIN_BTN2);
    gpio_set_irq_enabled_with_callback(PIN_BTN2, GPIO_IRQ_EDGE_FALL, true, &gpio_callback);
    if (DEBUG) printf("[INIT] Buttons Ready\n");
    /* End Initialize GP BUttons */


    /* SD Card Initialization */
    sd_mutex = xSemaphoreCreateMutex();

    FRESULT fr;
    static FATFS fs;
    while (true) {
        fr = f_mount(&fs, "", 1);
        if (fr == FR_OK) break;
        printf("[INIT] SD mount failed: %s (%d) - check wiring and that the card is FAT32/exFAT. Retrying...\n", FRESULT_str(fr), fr);
        sleep_ms(2000);
    }
    if (DEBUG) printf("[INIT] SD Card Ready\n");
    /* End SD Card Initialization */

    if (DEBUG) printf("[INIT] Initialization Completed in: %lums\n", to_ms_since_boot(get_absolute_time()) - t0);
}

int main() {
    speaker_init();

    xTaskCreateAffinitySet(TaskEYES, "TaskEYES", 1024, NULL, 1, 1, NULL);
    xTaskCreateAffinitySet(TaskAUDIO, "TaskAUDIO", 4096, NULL, 1, 2, NULL);
    xTaskCreateAffinitySet(TaskBTNS, "TaskBTNS", 1024, NULL, 2, 1, NULL);

    vTaskStartScheduler();

    // Should never reach here
    while (true) tight_loop_contents();
}
