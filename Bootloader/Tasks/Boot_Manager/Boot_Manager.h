/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __BOOT_MANAGER_H
#define __BOOT_MANAGER_H

/* Includes ------------------------------------------------------------------*/
#include "main.h"
/* Exported types ------------------------------------------------------------*/
typedef  void (*pFunction)(void);
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define ApplicationAddress          0x08008000U
#define APP_RUN_MAX_SIZE            0x00018000U   /* Sector 2+3+4 = 96 KB */
#define NVIC_VectTab_FLASH          ((uint32_t)0x08000000)
#define BackApplicationAddress      0x08020000U
#define BACK_APP_MAX_SIZE           0x00020000U   /* Sector 5 = 128 KB */
/* Exported functions ------------------------------------------------------- */
uint8_t IsValidApp(void);
void JumpToApp(void);
int8_t BackToApp(int32_t fl_size);
#endif /* __BOOT_MANAGER_H */

