#include "usb_print.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stream_buffer.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "usbd_cdc.h"
#include <stdbool.h>

#define USB_TX_STREAM_SIZE   2048U  // Ring buffer size in bytes
#define USB_CHUNK_SIZE       256U   // Max bytes sent per USB packet

extern USBD_HandleTypeDef hUsbDeviceHS;

static StreamBufferHandle_t xPrintStream = NULL;
static SemaphoreHandle_t xPrintMutex = NULL;
static uint8_t usb_tx_buf[USB_CHUNK_SIZE];
static bool usb_connected = false;

void USB_Print_Init(void)
{
    xPrintStream = xStreamBufferCreate(USB_TX_STREAM_SIZE, 1);
    xPrintMutex  = xSemaphoreCreateMutex();
}

/* Override newlib's _write syscall so standard printf() routes here */
int _write(int file, char *ptr, int len)
{
    (void)file;

    // If scheduler isn't running yet or buffers aren't created, drop cleanly
    if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING || !xPrintStream || !xPrintMutex)
    {
        return len;
    }

    // Lock mutex so two tasks don't interleave characters in the middle of a line
    if (xSemaphoreTake(xPrintMutex, pdMS_TO_TICKS(50)) == pdTRUE)
    {
        // Send bytes to stream buffer (wait up to 10ms if buffer is full, otherwise drop to avoid hanging)
        xStreamBufferSend(xPrintStream, ptr, (size_t)len, pdMS_TO_TICKS(10));
        xSemaphoreGive(xPrintMutex);
    }

    return len;
}

/* Background task that handles PA9 VBUS detection and flushes bytes to USB CDC */
void vUsbServiceTask(void *pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        // 1. Poll PA9 for software VBUS detection
        bool vbus_present = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_9) == GPIO_PIN_SET);

        if (vbus_present && !usb_connected)
        {
            HAL_PWREx_EnableUSBVoltageDetector();
            MX_USB_DEVICE_Init();
            usb_connected = true;
        }
        else if (!vbus_present && usb_connected)
        {
            USBD_DeInit(&hUsbDeviceHS);
            usb_connected = false;
        }

        // 2. Drain stream buffer to USB CDC if host is connected and endpoint is idle
        if (usb_connected && hUsbDeviceHS.dev_state == USBD_STATE_CONFIGURED)
        {
            USBD_CDC_HandleTypeDef *cdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceHS.pClassData;
            if (cdc != NULL && cdc->TxState == 0U && !xStreamBufferIsEmpty(xPrintStream))
            {
                size_t bytes = xStreamBufferReceive(xPrintStream, usb_tx_buf, sizeof(usb_tx_buf), 0);
                if (bytes > 0)
                {
                    CDC_Transmit_HS(usb_tx_buf, (uint16_t)bytes);
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
