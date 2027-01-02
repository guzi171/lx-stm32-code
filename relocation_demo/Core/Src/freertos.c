/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "usart.h"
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
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/* 链接器自动生成的 Load/Execution 符号（ARMCC/armlink） */
extern unsigned int Load$$RW_IRAM1$$RW$$Base;
extern unsigned int Load$$RW_IRAM1$$RW$$Limit;
extern unsigned int Load$$RW_IRAM1$$ZI$$Base;
extern unsigned int Load$$RW_IRAM1$$ZI$$Limit;
extern unsigned int Image$$RW_IRAM1$$RW$$Base;
extern unsigned int Image$$RW_IRAM1$$RW$$Limit;
extern unsigned int Image$$RW_IRAM1$$ZI$$Base;
extern unsigned int Image$$RW_IRAM1$$ZI$$Limit;
extern unsigned int Stack_Mem;

/* RW 段（已初始化，初值存于 Flash，运行时须搬运到 SRAM） */
volatile uint32_t g_reloc_rw_word = 0x12345678U;
volatile uint8_t  g_reloc_rw_byte = 0x5AU;

/* ZI/BSS 段（未初始化，运行时须清零） */
volatile uint32_t g_reloc_zi_word;
volatile uint32_t g_reloc_zi_buf[8];

/* 验证栈中单字节/多字节变量的内存对齐与地址分布 */
volatile uint32_t g_stack_addrs[5];
volatile uint32_t g_reloc_stage_flag = 3U; /* 1 = __main, 2 = bypass no reloc, 3 = my_relocate */

static void my_memory_copy_bytes(const uint8_t *src, uint8_t *dst, uint32_t byte_len)
{
  while (byte_len > 0U)
  {
    *dst++ = *src++;
    byte_len--;
  }
}

static void my_zero_init_bytes(uint8_t *dst, uint32_t byte_len)
{
  while (byte_len > 0U)
  {
    *dst++ = 0U;
    byte_len--;
  }
}

/* 仅供 startup_stm32f411xe.s Reset_Handler 在进入 main() 之前调用（避免清零自身运行中的 STACK！） */
void my_relocate(void)
{
  uint8_t *rw_load_base  = (uint8_t *)&Load$$RW_IRAM1$$RW$$Base;
  uint8_t *rw_exec_base  = (uint8_t *)&Image$$RW_IRAM1$$RW$$Base;
  uint8_t *rw_exec_limit = (uint8_t *)&Image$$RW_IRAM1$$RW$$Limit;
  uint8_t *zi_exec_base  = (uint8_t *)&Image$$RW_IRAM1$$ZI$$Base;
  uint8_t *zi_exec_limit = (uint8_t *)&Image$$RW_IRAM1$$ZI$$Limit;

  /* 直接读取启动文件导出的 Stack_Mem（主栈底），无论优化等级与是否内联都严禁清零 STACK 区间 */
  uint32_t stack_base = (uint32_t)&Stack_Mem;
  uint32_t zi_end = (uint32_t)zi_exec_limit;

  /* 1. 搬运 RW 段（按字节，杜绝参考代码中 uint32_t* + byte_size 越界 4 倍的 Bug） */
  my_memory_copy_bytes(rw_load_base, rw_exec_base, (uint32_t)(rw_exec_limit - rw_exec_base));

  /* 2. 清零 ZI/BSS 段（若 STACK 落入 ZI 区间内，停在 Stack_Mem 之前，绝不触碰栈空间） */
  if ((uint32_t)zi_exec_base < stack_base && zi_end > stack_base)
  {
    zi_end = stack_base;
  }
  if (zi_end > (uint32_t)zi_exec_base)
  {
    my_zero_init_bytes(zi_exec_base, zi_end - (uint32_t)zi_exec_base);
  }
}

/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  volatile uint8_t relocation_stack_1 = 0x11U;
  volatile uint8_t relocation_stack_2 = 0x22U;
  volatile uint8_t relocation_stack_3 = 0x33U;
  volatile uint8_t relocation_stack_4 = 0x44U;
  volatile uint8_t relocation_stack_5 = 0x55U;

  g_stack_addrs[0] = (uint32_t)&relocation_stack_1;
  g_stack_addrs[1] = (uint32_t)&relocation_stack_2;
  g_stack_addrs[2] = (uint32_t)&relocation_stack_3;
  g_stack_addrs[3] = (uint32_t)&relocation_stack_4;
  g_stack_addrs[4] = (uint32_t)&relocation_stack_5;

  (void)relocation_stack_1;
  (void)relocation_stack_2;
  (void)relocation_stack_3;
  (void)relocation_stack_4;
  (void)relocation_stack_5;

  printf("[Reloc] mode=%lu\r\n", (unsigned long)g_reloc_stage_flag);
  printf("[Reloc] Load RW:  0x%08lX..0x%08lX  ZI: 0x%08lX..0x%08lX\r\n",
         (unsigned long)&Load$$RW_IRAM1$$RW$$Base, (unsigned long)&Load$$RW_IRAM1$$RW$$Limit,
         (unsigned long)&Load$$RW_IRAM1$$ZI$$Base, (unsigned long)&Load$$RW_IRAM1$$ZI$$Limit);
  printf("[Reloc] Image RW: 0x%08lX..0x%08lX  ZI: 0x%08lX..0x%08lX\r\n",
         (unsigned long)&Image$$RW_IRAM1$$RW$$Base, (unsigned long)&Image$$RW_IRAM1$$RW$$Limit,
         (unsigned long)&Image$$RW_IRAM1$$ZI$$Base, (unsigned long)&Image$$RW_IRAM1$$ZI$$Limit);
  printf("[Reloc] rw_word=0x%08lX rw_byte=0x%02X zi_word=0x%08lX zi_buf[0]=0x%08lX\r\n",
         (unsigned long)g_reloc_rw_word, (unsigned int)g_reloc_rw_byte,
         (unsigned long)g_reloc_zi_word, (unsigned long)g_reloc_zi_buf[0]);
  printf("[Reloc] stack_addrs: %08lX %08lX %08lX %08lX %08lX\r\n",
         (unsigned long)g_stack_addrs[0], (unsigned long)g_stack_addrs[1],
         (unsigned long)g_stack_addrs[2], (unsigned long)g_stack_addrs[3],
         (unsigned long)g_stack_addrs[4]);

  for(;;)
  {
    osDelay(1000);
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
