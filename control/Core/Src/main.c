/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file    main.c
 * @brief   ControlBoard2027 <-> RadioBoard2027 SPI3 ping/pong smoke test
 *
 * TEMPORARY RAW-SPI TEST PROTOCOL, NOT ESP-HOSTED.
 * The ESP32-C5 must be flashed with a matching SPI-slave responder.
 ******************************************************************************
 */
/* USER CODE END Header */

#include "main.h"
#include "spi.h"
#include "gpio.h"

/* USER CODE BEGIN Includes */
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "usbd_cdc.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
/* USER CODE END Includes */

/* USER CODE BEGIN PD */
/* Exactly 16 bytes per SPI transaction, in both directions.
 *  [0..1] magic 'R' 'J'
 *  [2]    version 1
 *  [3]    type: 1=PING, 2=PONG
 *  [4..7] sequence (little-endian uint32)
 *  [8..11] payload "RJ27" (PONG echoes unchanged)
 *  [12..13] reserved test marker: 0x5A 0xA5
 *  [14..15] CRC16-CCITT-FALSE, little endian, over bytes [0..13]
 *
 * This is our temporary custom test frame, NOT an ESP-Hosted packet.
 */
#define RADIO_PACKET_LEN       16U
#define RADIO_PACKET_VERSION    1U
#define RADIO_TYPE_PING         1U
#define RADIO_TYPE_PONG         2U
#define RADIO_PERIOD_MS      1000U
#define RADIO_READY_MS        250U
#define RADIO_SPI_TIMEOUT_MS  100U
#define RADIO_RESET_LOW_MS     20U
#define RADIO_BOOT_WAIT_MS    550U
#define USB_LOG_DEPTH          12U
#define USB_LOG_WIDTH         120U
/* USER CODE END PD */

/* USER CODE BEGIN PV */
extern USBD_HandleTypeDef hUsbDeviceHS;  /* defined by usb_device.c */

static bool usb_started = false;
static bool usb_attached = false;
static uint32_t last_ping_ms = 0U;
static uint32_t next_sequence = 1U;

/* SPI buffers are persistent and not modified during the blocking transfer. */
static uint8_t spi_tx[RADIO_PACKET_LEN];
static uint8_t spi_rx[RADIO_PACKET_LEN];
static uint8_t spi_dummy[RADIO_PACKET_LEN] = {0};

/* A single asynchronous USB CDC TX buffer, plus a small message queue. */
static uint8_t cdc_tx[USB_LOG_WIDTH];
static char log_queue[USB_LOG_DEPTH][USB_LOG_WIDTH];
static uint8_t log_head = 0U, log_tail = 0U, log_count = 0U;
/* USER CODE END PV */

void SystemClock_Config(void);
static void MPU_Config(void);

/* USER CODE BEGIN PFP */
static void Log_Add(const char *fmt, ...);
static void USB_Service(void);
static void Radio_Reset(void);
static void Radio_PingPong(uint32_t seq);
/* USER CODE END PFP */

/* USER CODE BEGIN 0 */
static void Log_Add(const char *fmt, ...)
{
    /* All calls originate from main context, never from an ISR. */
    char *dst = log_queue[log_head];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(dst, USB_LOG_WIDTH - 3U, fmt, args);
    va_end(args);
    if (n < 0) return;
    size_t len = strlen(dst);
    dst[len++] = '\r';
    dst[len++] = '\n';
    dst[len] = '\0';

    if (log_count == USB_LOG_DEPTH)
    {
        /* Drop oldest line if the PC is disconnected for too long. */
        log_tail = (uint8_t)((log_tail + 1U) % USB_LOG_DEPTH);
        log_count--;
    }
    log_head = (uint8_t)((log_head + 1U) % USB_LOG_DEPTH);
    log_count++;
}

static void USB_Service(void)
{
    GPIO_PinState vbus = HAL_GPIO_ReadPin(VBUS_SENSE_GPIO_Port,
                                         VBUS_SENSE_Pin);
    if (vbus == GPIO_PIN_SET && !usb_attached)
    {
        if (!usb_started)
        {
            MX_USB_DEVICE_Init(); /* CubeMX implementation calls USBD_Start. */
            usb_started = true;
            usb_attached = true;
        }
        else if (USBD_Start(&hUsbDeviceHS) == USBD_OK)
        {
            usb_attached = true;
        }
    }
    else if (vbus == GPIO_PIN_RESET && usb_attached)
    {
        (void)USBD_Stop(&hUsbDeviceHS);
        usb_attached = false;
    }

    if (!usb_attached ||
        hUsbDeviceHS.dev_state != USBD_STATE_CONFIGURED ||
        log_count == 0U)
        return;

    USBD_CDC_HandleTypeDef *cdc =
        (USBD_CDC_HandleTypeDef *)hUsbDeviceHS.pClassData;
    if (cdc == NULL || cdc->TxState != 0U)
        return;

    /* Copy to a persistent buffer: CDC_Transmit_HS is asynchronous. */
    size_t len = strlen(log_queue[log_tail]);
    memcpy(cdc_tx, log_queue[log_tail], len);
    if (CDC_Transmit_HS(cdc_tx, (uint16_t)len) == USBD_OK)
    {
        log_tail = (uint8_t)((log_tail + 1U) % USB_LOG_DEPTH);
        log_count--;
    }
}

/* CRC16-CCITT-FALSE, polynomial 0x1021, initial value 0xFFFF. */
static uint16_t Radio_CRC16(const uint8_t *data, uint32_t count)
{
    uint16_t crc = 0xFFFFU;
    for (uint32_t i = 0U; i < count; ++i)
    {
        crc ^= (uint16_t)data[i] << 8;
        for (uint32_t b = 0U; b < 8U; ++b)
            crc = (crc & 0x8000U) ?
                (uint16_t)((crc << 1) ^ 0x1021U) : (uint16_t)(crc << 1);
    }
    return crc;
}

static void Radio_BuildFrame(uint8_t frame[RADIO_PACKET_LEN],
                             uint8_t type, uint32_t seq)
{
    memset(frame, 0, RADIO_PACKET_LEN);
    frame[0] = 'R'; frame[1] = 'J';
    frame[2] = RADIO_PACKET_VERSION;
    frame[3] = type;
    frame[4] = (uint8_t)(seq);
    frame[5] = (uint8_t)(seq >> 8);
    frame[6] = (uint8_t)(seq >> 16);
    frame[7] = (uint8_t)(seq >> 24);
    frame[8] = 'R'; frame[9] = 'J'; frame[10] = '2'; frame[11] = '7';
    frame[12] = 0x5AU; frame[13] = 0xA5U;
    uint16_t crc = Radio_CRC16(frame, 14U);
    frame[14] = (uint8_t)crc;
    frame[15] = (uint8_t)(crc >> 8);
}

static uint32_t Radio_GetSeq(const uint8_t frame[RADIO_PACKET_LEN])
{
    return ((uint32_t)frame[4]) |
           ((uint32_t)frame[5] << 8) |
           ((uint32_t)frame[6] << 16) |
           ((uint32_t)frame[7] << 24);
}

static bool Radio_IsPong(const uint8_t frame[RADIO_PACKET_LEN], uint32_t seq)
{
    uint16_t expected_crc = Radio_CRC16(frame, 14U);
    uint16_t got_crc = (uint16_t)frame[14] | ((uint16_t)frame[15] << 8);
    return frame[0] == 'R' && frame[1] == 'J' &&
           frame[2] == RADIO_PACKET_VERSION &&
           frame[3] == RADIO_TYPE_PONG &&
           Radio_GetSeq(frame) == seq &&
           memcmp(&frame[8], "RJ27", 4U) == 0 &&
           frame[12] == 0x5AU && frame[13] == 0xA5U &&
           expected_crc == got_crc;
}

/* Poll the level; EXTI IRQs are not required for this smoke test. */
static bool Wait_InputsHigh(bool need_data_ready, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    do
    {
        bool handshake = HAL_GPIO_ReadPin(ESP_HANDSHAKE_GPIO_Port,
                                           ESP_HANDSHAKE_Pin) == GPIO_PIN_SET;
        bool data_ready = !need_data_ready ||
            HAL_GPIO_ReadPin(ESP_DATA_READY_GPIO_Port,
                             ESP_DATA_READY_Pin) == GPIO_PIN_SET;
        if (handshake && data_ready) return true;
        HAL_Delay(1U);
    } while ((uint32_t)(HAL_GetTick() - start) < timeout_ms);
    return false;
}

static HAL_StatusTypeDef Radio_Transfer(const uint8_t *tx, uint8_t *rx)
{
    /* SPI3: mode 3, 8-bit, ~6 Mbit/s; CS is software GPIO PB5. */
    HAL_GPIO_WritePin(ESP_SPI_CS_GPIO_Port, ESP_SPI_CS_Pin, GPIO_PIN_RESET);
    HAL_Delay(1U); /* Conservative setup time for first bring-up. */
    HAL_StatusTypeDef rc = HAL_SPI_TransmitReceive(&hspi3,
                            (uint8_t *)tx, rx, RADIO_PACKET_LEN,
                            RADIO_SPI_TIMEOUT_MS);
    HAL_GPIO_WritePin(ESP_SPI_CS_GPIO_Port, ESP_SPI_CS_Pin, GPIO_PIN_SET);
    HAL_Delay(1U); /* CS deasserted between request and response. */
    return rc;
}

static void Radio_Reset(void)
{
    HAL_GPIO_WritePin(ESP_SPI_CS_GPIO_Port, ESP_SPI_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(ESP_RST_GPIO_Port, ESP_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(RADIO_RESET_LOW_MS);
    HAL_GPIO_WritePin(ESP_RST_GPIO_Port, ESP_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(RADIO_BOOT_WAIT_MS); /* Spec: >=500 ms after EN release. */
}

static void Radio_PingPong(uint32_t seq)
{
    /* Custom ESP smoke firmware must keep HANDSHAKE high when its SPI
     * slave transaction is queued and ready to be clocked by the STM32.
     */
    if (!Wait_InputsHigh(false, RADIO_READY_MS))
    {
        Log_Add("[RADIO] seq=%lu HANDSHAKE timeout (PB6=%u PB7=%u)",
                (unsigned long)seq,
                (unsigned)(HAL_GPIO_ReadPin(ESP_HANDSHAKE_GPIO_Port,
                                            ESP_HANDSHAKE_Pin) == GPIO_PIN_SET),
                (unsigned)(HAL_GPIO_ReadPin(ESP_DATA_READY_GPIO_Port,
                                            ESP_DATA_READY_Pin) == GPIO_PIN_SET));
        return;
    }

    Radio_BuildFrame(spi_tx, RADIO_TYPE_PING, seq);
    memset(spi_rx, 0, sizeof(spi_rx));
    HAL_StatusTypeDef rc = Radio_Transfer(spi_tx, spi_rx);
    if (rc != HAL_OK)
    {
        Log_Add("[SPI3 TX] PING seq=%lu HAL_ERROR=%u code=0x%08lX",
                (unsigned long)seq, (unsigned)rc,
                (unsigned long)HAL_SPI_GetError(&hspi3));
        return;
    }
    Log_Add("[SPI3 TX] PING seq=%lu len=%u CRC=0x%02X%02X",
            (unsigned long)seq, (unsigned)RADIO_PACKET_LEN,
            (unsigned)spi_tx[15], (unsigned)spi_tx[14]);

    /* ESP must process the request, queue a new SPI slave transaction,
     * then hold DATA_READY=1 AND HANDSHAKE=1 until STM32 clocks the PONG.
     */
    if (!Wait_InputsHigh(true, RADIO_READY_MS))
    {
        Log_Add("[SPI3 RX] seq=%lu DATA_READY/HANDSHAKE timeout",
                (unsigned long)seq);
        return;
    }

    memset(spi_rx, 0, sizeof(spi_rx));
    rc = Radio_Transfer(spi_dummy, spi_rx); /* Full duplex: clocks out PONG. */
    if (rc != HAL_OK)
    {
        Log_Add("[SPI3 RX] seq=%lu HAL_ERROR=%u code=0x%08lX",
                (unsigned long)seq, (unsigned)rc,
                (unsigned long)HAL_SPI_GetError(&hspi3));
        return;
    }

    if (Radio_IsPong(spi_rx, seq))
    {
        Log_Add("[SPI3 RX] PONG seq=%lu len=%u VALID",
                (unsigned long)seq, (unsigned)RADIO_PACKET_LEN);
    }
    else
    {
        uint16_t received_crc = (uint16_t)spi_rx[14] |
                                  ((uint16_t)spi_rx[15] << 8);
        Log_Add("[SPI3 RX] BAD seq=%lu type=0x%02X magic=%02X%02X crc=0x%04X",
                (unsigned long)Radio_GetSeq(spi_rx),
                (unsigned)spi_rx[3], (unsigned)spi_rx[0],
                (unsigned)spi_rx[1], (unsigned)received_crc);
        Log_Add("[SPI3 RX] raw=%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
                spi_rx[0], spi_rx[1], spi_rx[2], spi_rx[3],
                spi_rx[4], spi_rx[5], spi_rx[6], spi_rx[7],
                spi_rx[8], spi_rx[9], spi_rx[10], spi_rx[11],
                spi_rx[12], spi_rx[13], spi_rx[14], spi_rx[15]);
    }
}
/* USER CODE END 0 */

int main(void)
{
  /* USER CODE BEGIN 1 */
  /* USER CODE END 1 */

  MPU_Config();
  HAL_Init();
  /* USER CODE BEGIN Init */
  /* USER CODE END Init */

  SystemClock_Config();
  /* USER CODE BEGIN SysInit */
  /* USER CODE END SysInit */

  /* Minimal radio test: leave SDMMC, I2C, UART4, and other SPI disabled.
   * Keep auto MX_USB_DEVICE_Init call disabled in CubeMX Advanced Settings.
   */
  MX_GPIO_Init();
  MX_SPI3_Init();

  /* USER CODE BEGIN 2 */
  Radio_Reset();
  Log_Add("[RADIO] STM32 ready; SPI3 mode3 8bit 6Mbps; CS=PB5 HSK=PB6 DRDY=PB7");
  Log_Add("[RADIO] Expect custom 16-byte ESP32-C5 PING/PONG responder");
  last_ping_ms = HAL_GetTick();
  /* USER CODE END 2 */

  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */
    /* USER CODE BEGIN 3 */
    USB_Service();

    /* Start transactions only when there is a serial host to view the logs.
     * ESP32-C5 must have a matching custom SPI-slave test app installed.
     */
    if (usb_attached && hUsbDeviceHS.dev_state == USBD_STATE_CONFIGURED &&
        (uint32_t)(HAL_GetTick() - last_ping_ms) >= RADIO_PERIOD_MS)
    {
        last_ping_ms = HAL_GetTick();
        Radio_PingPong(next_sequence++);
    }

    USB_Service();
    HAL_Delay(5U);
    /* USER CODE END 3 */
  }
}

/* From the generated ControlBoard2027 main.c on radio-testing branch. */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_CRSInitTypeDef RCC_CRSInitStruct = {0};

  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);
  while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI48 | RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSI48State = RCC_HSI48_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 5;
  RCC_OscInitStruct.PLL.PLLN = 96;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 10;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_2;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
      RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2 |
      RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
      Error_Handler();

  __HAL_RCC_CRS_CLK_ENABLE();
  RCC_CRSInitStruct.Prescaler = RCC_CRS_SYNC_DIV1;
  RCC_CRSInitStruct.Source = RCC_CRS_SYNC_SOURCE_USB2;
  RCC_CRSInitStruct.Polarity = RCC_CRS_SYNC_POLARITY_RISING;
  RCC_CRSInitStruct.ReloadValue = __HAL_RCC_CRS_RELOADVALUE_CALCULATE(48000000,1000);
  RCC_CRSInitStruct.ErrorLimitValue = 34;
  RCC_CRSInitStruct.HSI48CalibrationValue = 32;
  HAL_RCCEx_CRSConfig(&RCC_CRSInitStruct);
}

/* USER CODE BEGIN 4 */
/* Radio handshake/data-ready GPIOs are polled; no EXTI callback needed. */
/* USER CODE END 4 */

static void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};
  HAL_MPU_Disable();
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1) {}
  /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  (void)file; (void)line;
  /* USER CODE END 6 */
}
#endif
