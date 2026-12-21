#include "control.hpp"
#include "main.h"
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "usb_print.h"

// Demo count test
static void TaskTEST(void* pvParameters) {
    uint32_t count = 0;
    for (;;) {
        printf("Count: %lu\n", count++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

extern "C" void control_init(void) {
    /* USB Initialization */
    USB_Print_Init();
    xTaskCreate(TaskUSB, "TaskUSB", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    /* End USB Intialization */

    // Temp demo task
    xTaskCreate(TaskTEST, "TaskTEST", 512, NULL, tskIDLE_PRIORITY + 3, NULL);
}