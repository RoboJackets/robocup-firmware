/* USER CODE BEGIN Header */
/**
 ******************************************************************************
  * @file    user_diskio.c
  * @brief   This file includes a diskio driver skeleton to be completed by the user.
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

#ifdef USE_OBSOLETE_USER_CODE_SECTION_0
/*
 * Warning: the user section 0 is no more in use (starting from CubeMx version 4.16.0)
 * To be suppressed in the future.
 * Kept to ensure backward compatibility with previous CubeMx versions when
 * migrating projects.
 * User code previously added there should be copied in the new user sections before
 * the section contents can be deleted.
 */
/* USER CODE BEGIN 0 */
/* USER CODE END 0 */
#endif

/* USER CODE BEGIN DECL */

/* Includes ------------------------------------------------------------------*/
#include <string.h>
#include "ff_gen_drv.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/

/* Private variables ---------------------------------------------------------*/
/* Disk status */
static volatile DSTATUS Stat = STA_NOINIT;
/* Polling driver for C4L2 SDMMC2; never initialize an absent card. */
#include "sdmmc.h"
#include <stdbool.h>
#define SD_TIMEOUT 1000U
static HAL_SD_CardInfoTypeDef sd_info;
static uint32_t sector_buf[128]; /* aligned, CPU polling only */
static bool sd_present(void) { return HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_5)==GPIO_PIN_RESET; }
static bool SD_WaitReady(void)
{
    uint32_t start=HAL_GetTick();
    do {
        if (!sd_present()) return false;
        if (HAL_SD_GetCardState(&hsd2)==HAL_SD_CARD_TRANSFER) return true;
        HAL_Delay(1);
    } while ((uint32_t)(HAL_GetTick()-start)<SD_TIMEOUT);
    return false;
}
static bool SD_Range(DWORD lba, UINT count)
{
    return count && lba<sd_info.LogBlockNbr && (uint64_t)count<=(uint64_t)sd_info.LogBlockNbr-lba;
}


/* USER CODE END DECL */

/* Private function prototypes -----------------------------------------------*/
DSTATUS USER_initialize (BYTE pdrv);
DSTATUS USER_status (BYTE pdrv);
DRESULT USER_read (BYTE pdrv, BYTE *buff, DWORD sector, UINT count);
#if _USE_WRITE == 1
  DRESULT USER_write (BYTE pdrv, const BYTE *buff, DWORD sector, UINT count);
#endif /* _USE_WRITE == 1 */
#if _USE_IOCTL == 1
  DRESULT USER_ioctl (BYTE pdrv, BYTE cmd, void *buff);
#endif /* _USE_IOCTL == 1 */

Diskio_drvTypeDef  USER_Driver =
{
  USER_initialize,
  USER_status,
  USER_read,
#if  _USE_WRITE
  USER_write,
#endif  /* _USE_WRITE == 1 */
#if  _USE_IOCTL == 1
  USER_ioctl,
#endif /* _USE_IOCTL == 1 */
};

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  Initializes a Drive
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_initialize (
	BYTE pdrv           /* Physical drive nmuber to identify the drive */
)
{
  /* USER CODE BEGIN INIT */
    (void)pdrv;
    if (!sd_present()) return Stat=STA_NOINIT|STA_NODISK;
    if (Stat==0) return 0;
    hsd2.Instance=SDMMC2;
    hsd2.Init.ClockEdge=SDMMC_CLOCK_EDGE_RISING;
    hsd2.Init.ClockPowerSave=SDMMC_CLOCK_POWER_SAVE_DISABLE;
    hsd2.Init.BusWide=SDMMC_BUS_WIDE_4B;
    hsd2.Init.HardwareFlowControl=SDMMC_HARDWARE_FLOW_CONTROL_DISABLE;
    hsd2.Init.ClockDiv=3;
    if (HAL_SD_Init(&hsd2)!=HAL_OK || HAL_SD_GetCardInfo(&hsd2,&sd_info)!=HAL_OK ||
        sd_info.LogBlockSize!=512U || !SD_WaitReady()) return Stat=STA_NOINIT;
    return Stat=0;
/* USER CODE END INIT */
}

/**
  * @brief  Gets Disk Status
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_status (
	BYTE pdrv       /* Physical drive number to identify the drive */
)
{
  /* USER CODE BEGIN STATUS */
    (void)pdrv;
    if (!sd_present()) Stat=STA_NOINIT|STA_NODISK;
    else Stat &= (DSTATUS)~STA_NODISK;
    return Stat;
/* USER CODE END STATUS */
}

/**
  * @brief  Reads Sector(s)
  * @param  pdrv: Physical drive number (0..)
  * @param  *buff: Data buffer to store read data
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to read (1..128)
  * @retval DRESULT: Operation result
  */
DRESULT USER_read (
	BYTE pdrv,      /* Physical drive nmuber to identify the drive */
	BYTE *buff,     /* Data buffer to store read data */
	DWORD sector,   /* Sector address in LBA */
	UINT count      /* Number of sectors to read */
)
{
  /* USER CODE BEGIN READ */
    if (USER_status(pdrv)) return RES_NOTRDY;
    if (!buff || !SD_Range(sector,count)) return RES_PARERR;
    for (UINT i=0;i<count;i++) {
        if (!SD_WaitReady() || HAL_SD_ReadBlocks(&hsd2,(uint8_t*)sector_buf,(uint32_t)(sector+i),1,SD_TIMEOUT)!=HAL_OK || !SD_WaitReady()) return RES_ERROR;
        memcpy(buff+i*512U,sector_buf,512);
    }
    return RES_OK;
/* USER CODE END READ */
}

/**
  * @brief  Writes Sector(s)
  * @param  pdrv: Physical drive number (0..)
  * @param  *buff: Data to be written
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to write (1..128)
  * @retval DRESULT: Operation result
  */
#if _USE_WRITE == 1
DRESULT USER_write (
	BYTE pdrv,          /* Physical drive nmuber to identify the drive */
	const BYTE *buff,   /* Data to be written */
	DWORD sector,       /* Sector address in LBA */
	UINT count          /* Number of sectors to write */
)
{
  /* USER CODE BEGIN WRITE */
    if (USER_status(pdrv)) return RES_NOTRDY;
    if (!buff || !SD_Range(sector,count)) return RES_PARERR;
    for (UINT i=0;i<count;i++) {
        memcpy(sector_buf,buff+i*512U,512);
        if (!SD_WaitReady() || HAL_SD_WriteBlocks(&hsd2,(uint8_t*)sector_buf,(uint32_t)(sector+i),1,SD_TIMEOUT)!=HAL_OK || !SD_WaitReady()) return RES_ERROR;
    }
    return RES_OK;
/* USER CODE END WRITE */
}
#endif /* _USE_WRITE == 1 */

/**
  * @brief  I/O control operation
  * @param  pdrv: Physical drive number (0..)
  * @param  cmd: Control code
  * @param  *buff: Buffer to send/receive control data
  * @retval DRESULT: Operation result
  */
#if _USE_IOCTL == 1
DRESULT USER_ioctl (
	BYTE pdrv,      /* Physical drive nmuber (0..) */
	BYTE cmd,       /* Control code */
	void *buff      /* Buffer to send/receive control data */
)
{
  /* USER CODE BEGIN IOCTL */
    if (USER_status(pdrv)) return RES_NOTRDY;
    if (cmd!=CTRL_SYNC && !buff) return RES_PARERR;
    switch(cmd) {
        case CTRL_SYNC: return SD_WaitReady()?RES_OK:RES_ERROR;
        case GET_SECTOR_COUNT: *(DWORD*)buff=(DWORD)sd_info.LogBlockNbr; return RES_OK;
        case GET_SECTOR_SIZE: *(WORD*)buff=512; return RES_OK;
        case GET_BLOCK_SIZE: *(DWORD*)buff=1; return RES_OK; /* No format or erase calls. */
        default: return RES_PARERR;
    }
/* USER CODE END IOCTL */
}
#endif /* _USE_IOCTL == 1 */

