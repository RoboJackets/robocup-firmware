#include "motors.hpp"

MotorController::MotorController(SPI_HandleTypeDef* spi_bus, SemaphoreHandle_t& spi_lock, uint16_t cs_pin, GPIO_TypeDef* cs_port)
    : _spi(spi_bus), _lock(spi_lock), _cs(cs_pin), _port(cs_port) {}

int MotorController::begin() {
    // Dummy command to prime pump
    MotorController::send_command(0);
    return MotorController::send_command(0);
}

int MotorController::send_command(int32_t setpoint) {
    motor_command_t cmd;
    cmd.velocity = setpoint;
    cmd.magic = MOTOR_COMMAND_MAGIC;
    motor_status_t new_status;

    if (xSemaphoreTake(_lock, portMAX_DELAY) == pdTRUE) {
        HAL_GPIO_WritePin(_port, _cs, GPIO_PIN_RESET);

        if (HAL_SPI_TransmitReceive(_spi, (uint8_t*)&cmd, (uint8_t*)&new_status, sizeof(cmd), MOTOR_SPI_TIMOUT_MS) != HAL_OK || new_status.magic != MOTOR_STATUS_MAGIC) {
            HAL_GPIO_WritePin(_port, _cs, GPIO_PIN_SET);
            xSemaphoreGive(_lock);
            return -1;
        }
        
        HAL_GPIO_WritePin(_port, _cs, GPIO_PIN_SET);
        status = new_status;

        xSemaphoreGive(_lock);
        return 0;
    }

    return -1;
}