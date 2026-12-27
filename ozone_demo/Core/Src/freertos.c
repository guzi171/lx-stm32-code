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
volatile uint32_t g_ozone_counter  = 0;
volatile int32_t  g_ozone_wave     = 0;
volatile uint32_t g_fault_trigger  = 0;
volatile uint32_t g_fault_dividend = 100;
volatile uint32_t g_fault_divisor  = 0;
volatile uint32_t g_fault_result   = 0;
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
static void ozone_fault_level2(uint32_t dividend, uint32_t divisor);
static void ozone_fault_level1(uint32_t step);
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
__attribute__((noinline)) static void ozone_fault_level2(uint32_t dividend, uint32_t divisor)
{
  volatile uint32_t local_a = dividend;
  volatile uint32_t local_b = divisor;
  /* 故意触发除零 UsageFault -> 升级为 HardFault，便于 Ozone 捕获完整调用栈与现场快照 */
  g_fault_result = local_a / local_b;
}

__attribute__((noinline)) static void ozone_fault_level1(uint32_t step)
{
  volatile uint32_t fault_step_tag = 0x5A00U | (step & 0xFFU);
  (void)fault_step_tag;
  ozone_fault_level2(g_fault_dividend, g_fault_divisor);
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
  int32_t wave_dir = 10;

  /* 开启 Cortex-M4 除零陷阱 (SCB->CCR.DIV_0_TRP, bit4) */
  SCB->CCR |= SCB_CCR_DIV_0_TRP_Msk;
  printf("[OzoneDemo] start, SCB->CCR=0x%08lX\r\n", (unsigned long)SCB->CCR);

  for (;;)
  {
    g_ozone_counter++;
    g_ozone_wave += wave_dir;
    if (g_ozone_wave >= 100 || g_ozone_wave <= 0)
    {
      wave_dir = -wave_dir;
    }

    printf("[OzoneDemo] cnt=%lu wave=%ld\r\n",
           (unsigned long)g_ozone_counter, (long)g_ozone_wave);

    if (g_ozone_counter >= 15U || g_fault_trigger != 0U)
    {
      g_fault_trigger = 1U;
      printf("[OzoneDemo] triggering div-by-zero HardFault...\r\n");
      osDelay(20);
      ozone_fault_level1(g_ozone_counter);
    }

    osDelay(200);
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

