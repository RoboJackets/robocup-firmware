/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file   fatfs.c
  * @brief  Code for fatfs applications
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
#include "fatfs.h"

uint8_t retUSER;    /* Return value for USER */
char USERPath[4];   /* USER logical drive path */
FATFS USERFatFS;    /* File system object for USER logical drive */
FIL USERFile;       /* File object for USER */

/* USER CODE BEGIN Variables */
#include "main.h"
#include <string.h>

/* USER CODE END Variables */

void MX_FATFS_Init(void)
{
  /*## FatFS: Link the USER driver ###########################*/
  retUSER = FATFS_LinkDriver(&USER_Driver, USERPath);

  /* USER CODE BEGIN Init */
  /* additional user code for init */
  /* USER CODE END Init */
}

/**
  * @brief  Gets Time from RTC
  * @param  None
  * @retval Time in DWORD
  */
DWORD get_fattime(void)
{
  /* USER CODE BEGIN get_fattime */
  /* Dynamic synthetic time: build date/time plus uptime. No RTC is fitted/configured.
   * Valid FAT timestamps, not the actual wall clock; reset restarts the time base. */
  static const char months[]="JanFebMarAprMayJunJulAugSepOctNovDec";
  static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
  const char *date=__DATE__, *time=__TIME__;
  unsigned month=1;
  while (month<12 && strncmp(date,months+3*(month-1),3)!=0) ++month;
  unsigned day=(date[4]==' '?0U:(unsigned)(date[4]-'0')*10U)+(unsigned)(date[5]-'0');
  unsigned year=(unsigned)(date[7]-'0')*1000U+(unsigned)(date[8]-'0')*100U+(unsigned)(date[9]-'0')*10U+(unsigned)(date[10]-'0');
  unsigned seconds=((time[0]-'0')*10U+time[1]-'0')*3600U+((time[3]-'0')*10U+time[4]-'0')*60U+((time[6]-'0')*10U+time[7]-'0')+HAL_GetTick()/1000U;
  day+=seconds/86400U; seconds%=86400U;
  for (;;) {
      unsigned limit=days[month-1]+(month==2 && year%4==0 && (year%100!=0 || year%400==0));
      if (day<=limit) break;
      day-=limit; if (++month>12) { month=1; ++year; }
  }
  if (year<1980 || year>2107) return (DWORD)((46UL<<25)|(1UL<<21)|(1UL<<16));
  return (DWORD)(((year-1980UL)<<25)|(month<<21)|(day<<16)|((seconds/3600U)<<11)|(((seconds/60U)%60U)<<5)|((seconds%60U)/2U));
/* USER CODE END get_fattime */
}

/* USER CODE BEGIN Application */

/* USER CODE END Application */
