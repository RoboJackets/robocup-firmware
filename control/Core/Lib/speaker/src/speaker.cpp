#include "speaker.hpp"

Speaker::Speaker(I2C_HandleTypeDef* i2c_bus, uint8_t address) :
    _i2c(i2c_bus), _addr(address) {}

int Speaker::begin(void) {
    if (HAL_I2C_IsDeviceReady(_i2c, _addr, 2, SPEAKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    uint8_t data;
    if (HAL_I2C_Mem_Read(_i2c, _addr, (uint8_t)SpeakerReg::WhoAmI, I2C_MEMADD_SIZE_8BIT, &data, sizeof(data), SPEAKER_I2C_TIMEOUT_MS) != HAL_OK || data != SPK_WHO_AM_I) return -1;
    return 0;
}

int Speaker::set_volume(uint8_t volume) {
    if (volume > SPK_MAX_VOLUME) volume = SPK_MAX_VOLUME;
    if (HAL_I2C_Mem_Write(_i2c, _addr, (uint8_t)SpeakerReg::Volume, I2C_MEMADD_SIZE_8BIT, &volume, sizeof(volume), SPEAKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}

int Speaker::play_track(uint16_t track) {
    uint16_t stop_cmd = SPK_STOP;
    if (HAL_I2C_Mem_Write(_i2c, _addr, (uint8_t)SpeakerReg::Track, I2C_MEMADD_SIZE_8BIT, (uint8_t*)&stop_cmd, sizeof(stop_cmd), SPEAKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    vTaskDelay(pdMS_TO_TICKS(20)); // Give time to read stop cmd
    if (HAL_I2C_Mem_Write(_i2c, _addr, (uint8_t)SpeakerReg::Track, I2C_MEMADD_SIZE_8BIT, (uint8_t*)&track, sizeof(track), SPEAKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}

int Speaker::play_animation(uint16_t animation) {
    uint16_t stop_cmd = SPK_STOP;
    if (HAL_I2C_Mem_Write(_i2c, _addr, (uint8_t)SpeakerReg::Animation, I2C_MEMADD_SIZE_8BIT, (uint8_t*)&stop_cmd, sizeof(stop_cmd), SPEAKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    vTaskDelay(pdMS_TO_TICKS(20)); // Give time to read stop cmd
    if (HAL_I2C_Mem_Write(_i2c, _addr, (uint8_t)SpeakerReg::Animation, I2C_MEMADD_SIZE_8BIT, (uint8_t*)&animation, sizeof(animation), SPEAKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}