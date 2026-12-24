#pragma once

#include "i2c_kicker.hpp"
#include "i2c.h"

// Timeout to use for I2C communications
#define KICKER_I2C_TIMEOUT_MS 100

class Kicker {
public:
    /**
     * Kicker constructor
     * 
     * @param i2c_bus i2c bus to use
     * @param address i2c address of kicker
     */
    Kicker(I2C_HandleTypeDef* i2c_bus, uint8_t address);

    /**
     * Intializes kicker communications
     * 
     * @return 0 on success, -1 on failure
     */
    int begin(void);

    /**
     * Writes command to kicker
     * 
     * @param cmd command to send
     * 
     * @return 0 on success, -1 on failure
     */
    int send_command(kicker_command_t cmd);

    /**
     * Reads kicker status
     * 
     * @param status writes status here
     * 
     * @return 0 on success, -1 on failure
     */
    int get_status(kicker_status_t* status);

    /**
     * Sends a restart command to the kicker
     * 
     * @return 0 on success, -1 on failure
     * 
     * @note Should call `begin()` again after a short delay to ensure connection
     */
    int reboot(void);

private:
    I2C_HandleTypeDef* _i2c;
    uint8_t _addr;
};