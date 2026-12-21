#include "control.hpp"
#include "main.h"
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "usb_print.h"

#include "types.hpp"
#include "config.hpp"

static robot_command_t command;
static robot_status_t status;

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

    for (;;) {


        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

static void TaskKicker(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(KICKER_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;) {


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