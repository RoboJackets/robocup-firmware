#pragma once

#include "spi_motors.hpp"
#include "spi.h"
#include "gpio.h"

#include "FreeRTOS.h"
#include "semphr.h"

// Timeout to use for SPI communications
#define MOTOR_SPI_TIMOUT_MS 20

class MotorController {
public:
    /**
     * Contructor for a motor object
     * 
     * @param motor_spi spi bus to be used for communication
     * @param spi_lock a corresponding lock to the given spi bus
     * @param cs_pin cs pin for the target motor
     */
    MotorController(SPI_HandleTypeDef* motor_spi, SemaphoreHandle_t& spi_lock, uint16_t cs_pin, GPIO_TypeDef* cs_port);

    /**
     * Initializes communication with motor
     * 
     * @return 0 on success, -1 on failure
     */
    int begin(void);

    /**
     * Sends new setpoint command to motor
     * 
     * @param setpoint target ticks/s motor velocity
     * 
     * @return 0 on success, -1 on failure
     * 
     * @note updates state information on success
     */
    int send_command(int32_t setpoint);

    // Reported motor status
    motor_status_t status;
private:
    SPI_HandleTypeDef* _spi;
    SemaphoreHandle_t& _lock;
    uint16_t _cs;
    GPIO_TypeDef* _port;
};