#pragma once

#include <stdint.h>
#include "i2c.h"

class IMU {
public:
    IMU(I2C_HandleTypeDef* i2c_bus, uint8_t address);

    int begin();
private:
    int write_reg(uint8_t reg, uint8_t data);
    int read_reg(uint8_t reg, uint8_t data);
};