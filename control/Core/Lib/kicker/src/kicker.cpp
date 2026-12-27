#include "kicker.hpp"

Kicker::Kicker(I2C_HandleTypeDef* i2c_bus, uint8_t address) :
    _i2c(i2c_bus), _addr(address) {}

int Kicker::begin(void) {
    if (HAL_I2C_IsDeviceReady(_i2c, _addr, 2, KICKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    uint8_t data;
    if (HAL_I2C_Mem_Read(_i2c, _addr, (uint8_t)KickerReg::WhoAmI, I2C_MEMADD_SIZE_8BIT, &data, sizeof(data), KICKER_I2C_TIMEOUT_MS) != HAL_OK && data != KICKER_WHO_AM_I) return -1;
    return 0;
}

int Kicker::send_command(kicker_command_t cmd) {
    if (Kicker::begin() < 0) return -1;
    // Set "magic" for heartbeat
    cmd.watchdog = KICKER_WHO_AM_I;
    if (HAL_I2C_Mem_Write(_i2c, _addr, (uint8_t)KICKER_REG_COMMAND, I2C_MEMADD_SIZE_8BIT, (uint8_t*)&cmd, sizeof(cmd), KICKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}

int Kicker::get_status(kicker_status_t* status) {
    if (Kicker::begin() < 0) return -1;

    if (HAL_I2C_Mem_Read(_i2c, _addr, (uint8_t)KICKER_REG_STATUS, I2C_MEMADD_SIZE_8BIT, (uint8_t*)status, sizeof(*status), KICKER_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}