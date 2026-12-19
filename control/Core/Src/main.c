/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "fatfs.h"
#include "spi.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "i2c.h"
#include "sdmmc.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "usbd_cdc.h"
#include "ff_gen_drv.h"
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MPU_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define IMU_ADDR (0x6AU << 1)
#define PERIOD_MS 500U
#define SPI_TIMEOUT 20U
#define RADIO_TIMEOUT 100U
#define OLED_I2C_TIMEOUT 30U
#define LED_BRIGHTNESS 0xE8U
#define LED_BLUE  0x0FU
#define LED_GREEN 0x0FU
#define LED_RED   0x0FU
#define LED_POLL_MS 500U
#if LED_BRIGHTNESS < 0xE0U || LED_BRIGHTNESS > 0xE9U
#error "LED gain must be 0..9 (0xE0..0xE9) for assembly testing"
#endif
#ifndef RADIO_ENABLE
#define RADIO_ENABLE 1
#endif
#define SD_FILE_NAME "TEST0/BRINGUP.TXT"

extern USBD_HandleTypeDef hUsbDeviceHS;
static uint8_t robot_id, oled_ready, imu_ready, imu_id, imu_id_valid;
static uint16_t oled_addr;
static uint8_t usb_connected, usb_was_configured;
static char sd_report[160] = "[SD] Not tested yet";
static char imu_init_report[160] = "[IMU] Not tested yet";
static char oled_report[128] = "[OLED] Not tested yet";
static uint8_t led_on, sd_done, sd_boot_present;
static volatile uint32_t button_count[3], button_last[3];
static uint32_t button_reported[3];
static uint32_t led_last, imu_last, hello_last, summary_last;
static uint8_t sd_det_stable, sd_det_sample, power_last;
static uint32_t sd_det_changed;
static uint32_t boot_at;
static uint8_t tx_buffer[256]; /* CDC owns this until TxState clears. */
#define LOG_N 24U
#define LOG_LEN 192U
static char log_queue[LOG_N][LOG_LEN];
static unsigned log_head, log_tail, log_count, log_dropped;

void SystemClock_Config(void);
static bool elapsed(uint32_t now, uint32_t start, uint32_t duration)
{ return (uint32_t)(now - start) >= duration; }
static bool pin_high(GPIO_TypeDef *port, uint16_t pin)
{ return HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_SET; }
static bool sd_present(void) { return !pin_high(GPIOD, GPIO_PIN_5); }
static uint8_t power_state(void)
{ return (uint8_t)(pin_high(GPIOE,GPIO_PIN_5) | (pin_high(GPIOE,GPIO_PIN_4)<<1) | (pin_high(GPIOA,GPIO_PIN_9)<<2)); }

/* Only main context may enqueue; ISRs only record events. Drop oldest on
 * overflow so an unplugged USB host cannot stall tests or grow memory use. */
static void Log(const char *fmt, ...)
{
    va_list ap;
    if (log_count == LOG_N) { log_tail=(log_tail+1U)%LOG_N; log_count--; log_dropped++; }
    va_start(ap, fmt);
    vsnprintf(log_queue[log_head], LOG_LEN, fmt, ap);
    va_end(ap);
    log_head=(log_head+1U)%LOG_N; log_count++;
}
static bool USB_Configured(void)
{ return usb_connected && hUsbDeviceHS.dev_state == USBD_STATE_CONFIGURED; }
static void USB_Flush(void)
{
    /* USB reset/disconnect IRQ can clear pClassData between the check and
     * CDC_Transmit_HS. Keep this short, nonblocking handoff atomic. */
    uint32_t primask=__get_PRIMASK();
    __disable_irq();
    USBD_CDC_HandleTypeDef *cdc=(USBD_CDC_HandleTypeDef *)hUsbDeviceHS.pClassData;
    if (!USB_Configured() || !cdc || cdc->TxState != 0U) {
        __set_PRIMASK(primask);
        return;
    }
    int n;
    if (log_dropped) {
        n=snprintf((char*)tx_buffer,sizeof(tx_buffer),"[USB] %u queued lines dropped\r\n",log_dropped);
        if (CDC_Transmit_HS(tx_buffer,(uint16_t)n)==USBD_OK) log_dropped=0;
    } else if (log_count) {
        n=snprintf((char*)tx_buffer,sizeof(tx_buffer),"%s\r\n",log_queue[log_tail]);
        if (CDC_Transmit_HS(tx_buffer,(uint16_t)n)==USBD_OK) {
            log_tail=(log_tail+1U)%LOG_N; log_count--;
        }
    }
    __set_PRIMASK(primask);
}
static void BootSummary(bool boot)
{
    uint8_t p=power_state();
    Log(boot ? "[RJ RoboCup] ControlBoard2027 C4L2 booted!" : "[RJ RoboCup] Assembly status summary");
    Log("[DIP] Robot ID: %u (0x%02X)",robot_id,robot_id);
    Log("%s",oled_report); Log("%s",imu_init_report); Log("%s",sd_report);
    Log("[POWER] 5V source=%u 3V3 source=%u VBUS=%u%s",p&1U,(p>>1)&1U,(p>>2)&1U,
        ((p&1U)!=((p>>1)&1U)) ? " MIXED RAIL FAULT" : "");
}
static void USB_Service(void)
{
    bool vbus=pin_high(GPIOA,GPIO_PIN_9);
    if (vbus && !usb_connected) {
        HAL_PWREx_EnableUSBVoltageDetector();
        MX_USB_DEVICE_Init(); usb_connected=1;
    } else if (!vbus && usb_connected) {
        (void)USBD_DeInit(&hUsbDeviceHS); usb_connected=0;
    }
    bool configured=USB_Configured();
    if (configured && !usb_was_configured) { BootSummary(false); summary_last=HAL_GetTick(); }
    usb_was_configured=configured;
    USB_Flush();
}
static uint8_t ReadRobotID(void)
{
    static const uint16_t pins[]={GPIO_PIN_7,GPIO_PIN_8,GPIO_PIN_9,GPIO_PIN_10,GPIO_PIN_14,GPIO_PIN_15};
    uint8_t id=0;
    for (unsigned i=0;i<6;i++) if (!pin_high(GPIOE,pins[i])) id|=(uint8_t)(1U<<i);
    return id;
}
/* Same frame/color editing style as prototype; one extra end byte for SK9822. */
static void LED_SetColors(uint8_t on)
{
    uint8_t frame[29]={0};
    for (uint32_t i=0;i<5U;i++) {
        uint32_t idx=4U+i*4U;
        frame[idx]=LED_BRIGHTNESS;
        frame[idx+1]=on ? LED_BLUE : 0x00;
        frame[idx+2]=on ? LED_GREEN : 0x00;
        frame[idx+3]=on ? LED_RED : 0x00;
    }
    for (uint32_t i=24U;i<sizeof(frame);i++) frame[i]=0xFF;
    HAL_StatusTypeDef st=HAL_SPI_Transmit(&hspi6,frame,sizeof(frame),SPI_TIMEOUT);
    if (st!=HAL_OK) Log("[LED] SPI6 transmit FAIL HAL=%d err=0x%lX",(int)st,(unsigned long)HAL_SPI_GetError(&hspi6));
}

/* GPIO open-drain bus recovery, before generated HAL I2C MSP initialization.
 * Never actively drive a bus high. Bounded even if a line is shorted. */
static bool I2C_Recover(GPIO_TypeDef *scl_port,uint16_t scl,GPIO_TypeDef *sda_port,uint16_t sda)
{
    GPIO_InitTypeDef g={0}; g.Mode=GPIO_MODE_OUTPUT_OD; g.Pull=GPIO_NOPULL; g.Speed=GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(scl_port,scl,GPIO_PIN_SET); HAL_GPIO_WritePin(sda_port,sda,GPIO_PIN_SET);
    g.Pin=scl; HAL_GPIO_Init(scl_port,&g); g.Pin=sda; HAL_GPIO_Init(sda_port,&g); HAL_Delay(1);
    for (unsigned i=0;i<9 && !pin_high(sda_port,sda);i++) {
        HAL_GPIO_WritePin(scl_port,scl,GPIO_PIN_RESET); HAL_Delay(1);
        HAL_GPIO_WritePin(scl_port,scl,GPIO_PIN_SET); HAL_Delay(1);
        if (!pin_high(scl_port,scl)) break;
    }
    if (pin_high(scl_port,scl)) {
        HAL_GPIO_WritePin(scl_port,scl,GPIO_PIN_RESET);
        HAL_GPIO_WritePin(sda_port,sda,GPIO_PIN_RESET); HAL_Delay(1);
        HAL_GPIO_WritePin(scl_port,scl,GPIO_PIN_SET); HAL_Delay(1);
        HAL_GPIO_WritePin(sda_port,sda,GPIO_PIN_SET); HAL_Delay(1);
    }
    return pin_high(scl_port,scl)&&pin_high(sda_port,sda);
}
static HAL_StatusTypeDef OLED_Send(uint8_t *data,uint16_t len)
{ return HAL_I2C_Master_Transmit(&hi2c3,oled_addr,data,len,OLED_I2C_TIMEOUT); }
static uint8_t OLED_ShowHello(void)
{
    HAL_Delay(100);
    if (HAL_I2C_IsDeviceReady(&hi2c3,0x3C<<1,2,20)==HAL_OK) oled_addr=0x3C<<1;
    else if (HAL_I2C_IsDeviceReady(&hi2c3,0x3D<<1,2,20)==HAL_OK) oled_addr=0x3D<<1;
    else return 0;
    uint8_t init[]={0x00,0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0x00,0x40,0x8D,0x14,0x20,0x02,
                    0xA1,0xC8,0xDA,0x12,0x81,0x7F,0xD9,0xF1,0xDB,0x40,0xA4,0xA6,0x2E};
    if (OLED_Send(init,sizeof(init))!=HAL_OK) return 0;
    uint8_t clear[129]={0x40};
    for (uint8_t page=0;page<8;page++) {
        uint8_t pos[]={0x00,(uint8_t)(0xB0|page),0x00,0x10};
        if (OLED_Send(pos,sizeof(pos))!=HAL_OK || OLED_Send(clear,sizeof(clear))!=HAL_OK) return 0;
    }
    uint8_t text_pos[]={0x00,0xB3,0x08,0x12};
    if (OLED_Send(text_pos,sizeof(text_pos))!=HAL_OK) return 0;
    /* Same HELLO RJ bitmap as prototype. Physical orientation is a visual check. */
    uint8_t text[]={0x40,0x7F,0x08,0x08,0x08,0x7F,0x00,0x7F,0x49,0x49,0x49,0x41,0x00,
        0x7F,0x40,0x40,0x40,0x40,0x00,0x7F,0x40,0x40,0x40,0x40,0x00,
        0x3E,0x41,0x41,0x41,0x3E,0x00,0,0,0,0,0,0,
        0x7F,0x09,0x19,0x29,0x46,0x00,0x20,0x40,0x41,0x3F,0x01,0x00};
    uint8_t display_on[]={0x00,0xAF};
    return OLED_Send(text,sizeof(text))==HAL_OK && OLED_Send(display_on,sizeof(display_on))==HAL_OK;
}
static HAL_StatusTypeDef IMU_ReadReg(uint8_t reg,uint8_t *data,uint16_t len)
{ return HAL_I2C_Mem_Read(&hi2c4,IMU_ADDR,reg,I2C_MEMADD_SIZE_8BIT,data,len,30); }
static HAL_StatusTypeDef IMU_WriteReg(uint8_t reg,uint8_t val)
{ return HAL_I2C_Mem_Write(&hi2c4,IMU_ADDR,reg,I2C_MEMADD_SIZE_8BIT,&val,1,30); }
static uint8_t IMU_Init(void)
{
    imu_id_valid=IMU_ReadReg(0x0F,&imu_id,1)==HAL_OK;
    if (!imu_id_valid || imu_id!=0x70U) return 0;
    /* LSM6DSV32X, NOT 320X. Reset, BDU + IF_INC, +/-4g, +/-250 dps, 120 Hz HP. */
    if (IMU_WriteReg(0x12,0x01)!=HAL_OK) return 0;
    uint32_t start=HAL_GetTick(); uint8_t v=1;
    do { if (IMU_ReadReg(0x12,&v,1)!=HAL_OK) return 0; if (!(v&1U)) break; HAL_Delay(1); }
    while (!elapsed(HAL_GetTick(),start,50));
    if (v&1U) return 0;
    if (IMU_WriteReg(0x10,0)!=HAL_OK || IMU_WriteReg(0x11,0)!=HAL_OK ||
        IMU_WriteReg(0x12,0x44)!=HAL_OK || IMU_WriteReg(0x17,0x00)!=HAL_OK ||
        IMU_WriteReg(0x15,0x01)!=HAL_OK || IMU_WriteReg(0x10,0x06)!=HAL_OK ||
        IMU_WriteReg(0x11,0x06)!=HAL_OK) return 0;
    if (IMU_ReadReg(0x12,&v,1)!=HAL_OK || (v&0x44U)!=0x44U) return 0;
    return 1;
}
static void IMU_Report(void)
{
    if (!imu_ready) {
        imu_ready=IMU_Init();
        if (!imu_ready) {
            if (imu_id_valid) snprintf(imu_init_report,sizeof(imu_init_report),"[IMU] INIT/COMMS FAIL WHO_AM_I=0x%02X err=0x%lX",imu_id,(unsigned long)HAL_I2C_GetError(&hi2c4));
            else snprintf(imu_init_report,sizeof(imu_init_report),"[IMU] INIT/COMMS FAIL WHO_AM_I unreadable err=0x%lX",(unsigned long)HAL_I2C_GetError(&hi2c4));
            Log("%s",imu_init_report); return;
        }
        Log("[IMU] Recovered WHO_AM_I=0x%02X",imu_id);
        snprintf(imu_init_report,sizeof(imu_init_report),"[IMU] Ready, WHO_AM_I=0x%02X",imu_id);
        return;
    }
    uint8_t status, data[12];
    if (IMU_ReadReg(0x1E,&status,1)!=HAL_OK) goto fail;
    if ((status&3U)!=3U) { Log("[IMU] Samples not both ready, STATUS=0x%02X",status); return; }
    if (IMU_ReadReg(0x22,data,sizeof(data))!=HAL_OK) goto fail;
    int32_t a[3],g[3];
    for (unsigned i=0;i<3;i++) {
        int16_t gr=(int16_t)((uint16_t)data[i*2]|((uint16_t)data[i*2+1]<<8));
        int16_t ac=(int16_t)((uint16_t)data[6+i*2]|((uint16_t)data[7+i*2]<<8));
        g[i]=(int32_t)gr*875/100; a[i]=(int32_t)ac*122/1000;
    }
    Log("[IMU] A(mg) X=%ld Y=%ld Z=%ld | G(mdps) X=%ld Y=%ld Z=%ld",(long)a[0],(long)a[1],(long)a[2],(long)g[0],(long)g[1],(long)g[2]);
    return;
fail:
    Log("[IMU] Read failed (I2C4) err=0x%lX",(unsigned long)HAL_I2C_GetError(&hi2c4)); imu_ready=0;
    snprintf(imu_init_report,sizeof(imu_init_report),"[IMU] COMMS FAIL after init, last WHO_AM_I=0x%02X",imu_id);
}

/* Filesystem test uses the generated USER_Driver, implemented in user_diskio.c. */
static void SD_RunTest(void)
{
    if (!sd_boot_present || !sd_present()) { snprintf(sd_report,sizeof(sd_report),"[SD] CARD NOT DETECTED at boot - skipped; insert and reboot"); return; }
    const char *stage="link"; FRESULT fr=FR_DISK_ERR; bool linked=false,mounted=false,opened=false;
    char dir[24],path[40],payload[96],verify[96]; UINT n=0; int len;
    MX_FATFS_Init();
    if (retUSER != 0U) goto fail;
    linked=true;
    snprintf(dir,sizeof(dir),"%sTEST0",USERPath); snprintf(path,sizeof(path),"%s%s",USERPath,SD_FILE_NAME);
    stage="mount/init"; fr=f_mount(&USERFatFS,USERPath,1); mounted=true; if (fr!=FR_OK) goto fail;
    stage="mkdir"; fr=f_mkdir(dir); if (fr!=FR_OK && fr!=FR_EXIST) goto fail;
    stage="open write"; fr=f_open(&USERFile,path,FA_WRITE|FA_CREATE_ALWAYS); if (fr!=FR_OK) goto fail; opened=true;
    len=snprintf(payload,sizeof(payload),"RJ RoboCup C4L2 assembly test\r\nRobot ID: %u\r\n",robot_id);
    stage="write"; fr=f_write(&USERFile,payload,(UINT)len,&n); if (fr!=FR_OK) goto fail;
    if (n!=(UINT)len) { fr=FR_DISK_ERR; goto fail; }
    stage="sync"; fr=f_sync(&USERFile); if (fr!=FR_OK) goto fail;
    stage="close write"; fr=f_close(&USERFile); if (fr!=FR_OK) goto fail; opened=false;
    stage="open read"; fr=f_open(&USERFile,path,FA_READ); if (fr!=FR_OK) goto fail; opened=true;
    stage="readback"; fr=f_read(&USERFile,verify,sizeof(verify),&n);
    if (fr!=FR_OK) goto fail;
    if (n!=(UINT)len || memcmp(payload,verify,(size_t)len)!=0) { fr=FR_DISK_ERR; goto fail; }
    stage="close read"; fr=f_close(&USERFile); if (fr!=FR_OK) goto fail; opened=false;
    snprintf(sd_report,sizeof(sd_report),"[SD] DETECTED PASS: TEST0/BRINGUP.TXT written and verified (%u bytes)",(unsigned)len);
    goto cleanup;
fail:
    snprintf(sd_report,sizeof(sd_report),"[SD] DETECTED FAIL at %s: FatFs=%d HAL_SD=0x%lX",stage,(int)fr,(unsigned long)HAL_SD_GetError(&hsd2));
cleanup:
    if (opened) (void)f_close(&USERFile);
    if (mounted) (void)f_mount(NULL,USERPath,0);
    if (linked) (void)FATFS_UnLinkDriver(USERPath);
}

/* Raw SPI assembly protocol (NOT ESP-Hosted): 16-byte PING/PONG frame,
 * little-endian sequence, complement and constant check bytes. Two separate
 * CS assertions; ESP sets DR only when a pong is queued. */
#if RADIO_ENABLE
static uint8_t radio_tx[16],radio_rx[16];
static uint32_t radio_seq,radio_start,radio_cycles,radio_period,radio_reset_at;
static enum { R_RESET_LOW,R_BOOT,R_IDLE,R_WAIT_PONG } radio_state;
static void Radio_Frame(uint8_t *p,const char *magic,uint32_t seq)
{
    memcpy(p,magic,4);
    for (unsigned i=0;i<4;i++) {p[4+i]=(uint8_t)(seq>>(8*i));p[8+i]=(uint8_t)~p[4+i];}
    p[12]=0xA5;p[13]=0x5A;p[14]=0xC3;p[15]=0x3C;
}
static bool Radio_Handshake(void){return pin_high(GPIOB,GPIO_PIN_7);}
static bool Radio_DataReady(void){return pin_high(GPIOB,GPIO_PIN_6);}
static void Radio_Reset(uint32_t now)
{
    HAL_GPIO_WritePin(GPIOG,GPIO_PIN_15,GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOE,GPIO_PIN_1,GPIO_PIN_RESET); radio_reset_at=now;radio_state=R_RESET_LOW;
}
static bool Radio_Transfer(void)
{
    HAL_GPIO_WritePin(GPIOG,GPIO_PIN_15,GPIO_PIN_RESET);
    HAL_StatusTypeDef st=HAL_SPI_TransmitReceive(&hspi1,radio_tx,radio_rx,sizeof(radio_tx),SPI_TIMEOUT);
    HAL_GPIO_WritePin(GPIOG,GPIO_PIN_15,GPIO_PIN_SET);
    return st==HAL_OK;
}
static void Radio_Fail(const char *reason,uint32_t now)
{ Log("[ESP] PING FAIL seq=%lu: %s HS=%u DR=%u",(unsigned long)radio_seq,reason,Radio_Handshake(),Radio_DataReady());(void)now;radio_state=R_IDLE; }
static void Radio_Service(uint32_t now)
{
    if (radio_state==R_RESET_LOW) { if(elapsed(now,radio_reset_at,10)){HAL_GPIO_WritePin(GPIOE,GPIO_PIN_1,GPIO_PIN_SET);radio_reset_at=now;radio_state=R_BOOT;} return; }
    if (radio_state==R_BOOT) { if(elapsed(now,radio_reset_at,500)){radio_state=R_IDLE;radio_period=now-PERIOD_MS;} return; }
    if (radio_state==R_IDLE && elapsed(now,radio_period,PERIOD_MS)) {
        radio_period=now;radio_seq++;
        if(!Radio_Handshake()){Radio_Fail("handshake not ready",now);return;}
        /* If prior reply was left queued, next PING replaces it on the slave. */
        Radio_Frame(radio_tx,"PING",radio_seq);radio_start=now;radio_cycles=DWT->CYCCNT;
        if(!Radio_Transfer()){Radio_Fail("SPI transmit",now);return;}
        radio_state=R_WAIT_PONG;
    } else if (radio_state==R_WAIT_PONG) {
        if(elapsed(now,radio_start,RADIO_TIMEOUT)){Radio_Fail("PONG timeout",now);return;}
        if(!Radio_Handshake()||!Radio_DataReady())return;
        memset(radio_tx,0,sizeof(radio_tx));
        if(!Radio_Transfer()){Radio_Fail("SPI receive",now);return;}
        uint32_t cycles=DWT->CYCCNT-radio_cycles;
        Radio_Frame(radio_tx,"PONG",radio_seq);
        if(memcmp(radio_rx,radio_tx,sizeof(radio_rx))!=0){Radio_Fail("invalid PONG/sequence",now);return;}
        uint32_t hz=SystemCoreClock; /* CMSIS core clock, updated by HAL RCC. */
        uint32_t us=(hz && cycles) ? (uint32_t)((uint64_t)cycles*1000000ULL/hz) : (HAL_GetTick()-radio_start)*1000U;
        Log("[ESP] PING/PONG PASS seq=%lu RTT~%lu us",(unsigned long)radio_seq,(unsigned long)us);radio_state=R_IDLE;
    }
}
#endif
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_SPI1_Init();
  MX_SPI6_Init();
  /* USER CODE BEGIN 2 */
    /* 50 ms settling for the DIP pull-ups and card-detect switch. */
    HAL_Delay(50); robot_id=ReadRobotID(); sd_boot_present=sd_present();
    sd_det_stable=sd_det_sample=sd_boot_present; boot_at=HAL_GetTick(); power_last=power_state();
    /* CubeMX GPIO init MUST deselect all CS and release OD ESP_RST. */
#if RADIO_ENABLE
    HAL_GPIO_WritePin(GPIOE,GPIO_PIN_1,GPIO_PIN_RESET);
    CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk; DWT->CYCCNT=0; DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;
    Radio_Reset(HAL_GetTick());
#endif
    LED_SetColors(0); led_last=HAL_GetTick();
    USB_Service();
    /* GPIO port clocks are needed even when CubeMX leaves these in AF until MSP. */
    __HAL_RCC_GPIOA_CLK_ENABLE();__HAL_RCC_GPIOC_CLK_ENABLE();__HAL_RCC_GPIOD_CLK_ENABLE();
    bool oled_bus=I2C_Recover(GPIOA,GPIO_PIN_8,GPIOC,GPIO_PIN_9);
    MX_I2C3_Init(); oled_ready=oled_bus && OLED_ShowHello();
    snprintf(oled_report,sizeof(oled_report),"[OLED] %s, address: 0x%02X%s",oled_ready?"COMMS OK (verify HELLO RJ visually)":"COMMS FAIL",oled_addr>>1,oled_bus?"":" bus stuck");
    bool imu_bus=I2C_Recover(GPIOD,GPIO_PIN_12,GPIOD,GPIO_PIN_13);
    MX_I2C4_Init(); imu_ready=imu_bus && IMU_Init();
    if(imu_id_valid)snprintf(imu_init_report,sizeof(imu_init_report),"[IMU] %s, WHO_AM_I=0x%02X (expected 0x70)",imu_ready?"Ready +/-4g +/-250dps 120Hz":"INIT FAIL",imu_id);
    else snprintf(imu_init_report,sizeof(imu_init_report),"[IMU] INIT FAIL, WHO_AM_I unreadable%s",imu_bus?"":"; bus stuck");
    if (!sd_boot_present) { sd_done=1; snprintf(sd_report,sizeof(sd_report),"[SD] CARD NOT DETECTED - skipped; insert and reboot"); }
    BootSummary(true); imu_last=hello_last=summary_last=HAL_GetTick();
/* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
        uint32_t now=HAL_GetTick(); USB_Service();
        bool det=sd_present();
        if(det!=sd_det_sample){sd_det_sample=det;sd_det_changed=now;}
        if(det!=sd_det_stable && elapsed(now,sd_det_changed,50)){sd_det_stable=det;Log("[SD] card %s; reboot to run file test",det?"inserted":"removed");}
        uint8_t p=power_state(); if(p!=power_last){Log("[POWER] source change 5V=%u 3V3=%u VBUS=%u; reboot recommended",p&1U,(p>>1)&1U,(p>>2)&1U);power_last=p;}
        if(elapsed(now,led_last,LED_POLL_MS)){led_last=now;led_on=!led_on;LED_SetColors(led_on);}
        if(elapsed(now,imu_last,PERIOD_MS)){imu_last=now;IMU_Report();}
        for(unsigned i=0;i<3;i++){uint32_t count=button_count[i];if(count!=button_reported[i]){Log("[BUTTON] BTN%u pressed! count=%lu",i,(unsigned long)count);button_reported[i]=count;}}
#if RADIO_ENABLE
        Radio_Service(HAL_GetTick());
#endif
        if(elapsed(now,hello_last,1000)){hello_last=now;Log("[RJ RoboCup] Hello World! Robot ID: %u, Uptime: %lu seconds",robot_id,(unsigned long)(now/1000U));}
        if(elapsed(now,summary_last,10000)){summary_last=now;BootSummary(false);}
        /* Defer card I/O until other tests/USB have had time to start; never
         * invoke HAL_SD_Init for an empty socket. FatFs is synchronous. */
        if(!sd_done && elapsed(now,boot_at,2000) && (USB_Configured() || elapsed(now,boot_at,5000))
#if RADIO_ENABLE
            && radio_state!=R_WAIT_PONG
#endif
        ) {sd_done=1;Log("[SD] CARD DETECTED - running FatFs test");USB_Flush();SD_RunTest();Log("%s",sd_report);}
        USB_Flush(); HAL_Delay(1);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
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
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    unsigned i;
    if(pin==GPIO_PIN_11)i=0;else if(pin==GPIO_PIN_14)i=1;else if(pin==GPIO_PIN_15)i=2;else return;
    uint32_t now=HAL_GetTick();
    if (!button_count[i] || elapsed(now,button_last[i],30)) {button_last[i]=now;button_count[i]++;}
}
/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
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
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
