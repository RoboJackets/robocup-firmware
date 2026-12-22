#include "control.hpp"
#include "main.h"
#include <stdio.h>
#include "spi.h"
#include "gpio.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "usb_print.h"
#include "motors.hpp"
#include "kicker.hpp"

#include "types.hpp"
#include "config.hpp"

static robot_command_t command;
static robot_status_t status;

SemaphoreHandle_t spi2_lock;
SemaphoreHandle_t spi3_lock;

static MotorController motors[5] = {
    MotorController(&hspi3, spi3_lock, MOTOR0_SPI_CS_Pin, MOTOR0_SPI_CS_GPIO_Port),
    MotorController(&hspi2, spi2_lock, MOTOR1_SPI_CS_Pin, MOTOR1_SPI_CS_GPIO_Port),
    MotorController(&hspi2, spi2_lock, MOTOR2_SPI_CS_Pin, MOTOR2_SPI_CS_GPIO_Port),
    MotorController(&hspi3, spi3_lock, MOTOR3_SPI_CS_Pin, MOTOR3_SPI_CS_GPIO_Port),
    MotorController(&hspi3, spi3_lock, DRIBBLER_SPI_CS_Pin, DRIBBLER_SPI_CS_GPIO_Port),
};

static Kicker kicker(&hi2c1, KICKER_I2C_ADDRESS);

// Demo count test
static void TaskTEST(void* pvParameters) {
    uint32_t count = 0;
    for (;;) {
        printf("Count: %lu\n", count++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void TaskMotion(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(MOTION_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();
    
    spi2_lock = xSemaphoreCreateMutex();
    spi3_lock = xSemaphoreCreateMutex();

    while (1) {
        int8_t ready = 0;
        for (auto motor : motors) {
            ready += motor.begin();
        }
        if (ready == 0) break;
        printf("[MOTION] Motors failed to initialize: %d\n", ready);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    printf("[MOTION] Motors successfully initialized\n");

    for (;;) {
        // Temp dummy commands
        for (auto motor : motors) {
            motor.send_command(0);
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

static void TaskKicker(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(KICKER_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (kicker.begin() != 0) {
        printf("[KICKER] Kicker failed to initialize\n");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    printf("[KICKER] Kicker successfully initialized\n");

    for (;;) {
        kicker_command_t kcmd;
        kicker_status_t kstatus;
        // Dummy commands for real process
        kicker.send_command(kcmd);
        kicker.get_status(&kstatus);


        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

extern "C" void control_init(void) {
    /* USB Initialization */
    USB_Print_Init();
    xTaskCreate(TaskUSB, "TaskUSB", 512, NULL, tskIDLE_PRIORITY + 0, NULL);
    /* End USB Intialization */

    /* Motor Initialization */
    xTaskCreate(TaskMotion, "TaskMotion", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    /* End Motor Initialization */

    /* Kicker Initialization */
    xTaskCreate(TaskKicker, "TaskKicker", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    /* End Kicker Initialization */

    // Temp demo task
    xTaskCreate(TaskTEST, "TaskTEST", 512, NULL, tskIDLE_PRIORITY + 0, NULL);
}