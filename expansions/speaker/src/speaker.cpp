#include "speaker.hpp"

// I2C register information
struct i2c_mem_t {
    volatile uint8_t mem[I2C_MEM_SIZE];
    uint16_t mem_address;
    bool mem_address_written;
} context;

SemaphoreHandle_t sd_mutex;

static inline uint16_t reg_read16(uint8_t reg) {
    return *(volatile uint16_t*) &(context.mem[reg]);
}

static inline void reg_write16(uint8_t reg, uint16_t data) {
    *(volatile uint16_t*) &context.mem[reg] = data;
}

static I2S_Player player(PIN_DIN, PIN_BCLK);

void TaskAUDIO(void* pvParameters) {
    uint16_t last_track = SPK_STOP;
    bool loaded = false;

    player.begin();

    for (;;) {
        uint16_t new_track = reg_read16(SPK_REG_TRACK);

        if (new_track != last_track) {
            if (loaded) {
                player.flush();
                xSemaphoreTake(sd_mutex, portMAX_DELAY);
                player.close();
                xSemaphoreGive(sd_mutex);
                loaded = false;
            }
            last_track = new_track;

            if (last_track == SPK_STOP) continue;

            char audio_path[64];
            snprintf(audio_path, sizeof(audio_path), "%s%d%s", TRACK_PATH_START, new_track, TRACK_PATH_END);
            if (DEBUG) printf("[AUDIO] Attempting to load %s\n", audio_path);

            xSemaphoreTake(sd_mutex, portMAX_DELAY);
            int r = player.load(audio_path);
            xSemaphoreGive(sd_mutex);

            loaded = r == 0;

            if (DEBUG && !loaded) printf("[AUDIO] Failed to open (%d): %s\n", r, audio_path);
            if (DEBUG && loaded) printf("[AUDIO] Successfully opened: %s\n", audio_path);
        }

        if (!loaded) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        player.set_volume(context.mem[SPK_REG_VOLUME]);

        xSemaphoreTake(sd_mutex, portMAX_DELAY);
        int status = player.play();
        xSemaphoreGive(sd_mutex);

        if (status != 0) {
            if (DEBUG) printf(status < 0 ? "[AUDIO] Audio Play Error!\n" : "[AUDIO] Track %d complete!", last_track);
            player.flush();
            xSemaphoreTake(sd_mutex, portMAX_DELAY);
            player.close();
            xSemaphoreGive(sd_mutex);
            loaded = false;
            reg_write16(SPK_REG_TRACK, SPK_STOP);
            continue;
        }

        if (!player.need_servicing()) vTaskDelay(pdMS_TO_TICKS(2));
    }
}

void speaker_init() {
    stdio_init_all();
    sleep_ms(5000);

    memset(&context, 0, sizeof(context));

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
}

int main() {
    speaker_init();

    xTaskCreateAffinitySet(TaskAUDIO, "TaskAUDIO", 4096, NULL, 1, 2, NULL);

    vTaskStartScheduler();

    while (true) tight_loop_contents();
}
