/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "bsp_key.h"
#include "bsp_led.h"
#include "queue.h"
#include "my_debug.h"
#include "usart.h"
#include "elog.h"
#include "SEGGER_RTT.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define key_wait_time 1000	// 按键判断为长按时间 (单位：毫秒)
#define UART_AB_BUF_SIZE 16 // V1 A-B Buffer 单块大小
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
/* FreeRTOS key 任务 */
osThreadId_t key_task_handle; // key 任务句柄
const osThreadAttr_t key_task_attributes = {
	.name = "key_task",
	.stack_size = 128 * 2,
	.priority = (osPriority_t) osPriorityHigh,
}; 

/* FreeRTOS led 任务 */
osThreadId_t led_task_handle; // led 任务句柄
const osThreadAttr_t led_task_attributes = {
	.name = "led_task",
	.stack_size = 128 * 2,
	.priority = (osPriority_t) osPriorityRealtime,
}; 

/* 按键事件队列 */
QueueHandle_t  key_event_queue 	= NULL;
/* 按键中断队列 */
QueueHandle_t  key_irq_queue 	= NULL;

/* V1 串口 A-B Buffer 与通知队列 */
uint8_t g_uart_buf_a[UART_AB_BUF_SIZE] = {0};
uint8_t g_uart_buf_b[UART_AB_BUF_SIZE] = {0};
uint8_t g_rx_byte = 0;
uint8_t g_active_buf = 0; // 0: Buffer A, 1: Buffer B
uint8_t g_rx_idx = 0;
QueueHandle_t uart_rx_queue = NULL;

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 8,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
void key_task(void *argument);
void led_task(void *argument);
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
  key_event_queue = xQueueCreate(5, sizeof(key_event_t));
  key_irq_queue   = xQueueCreate(5, sizeof(key_irq_edge_t *));
  uart_rx_queue   = xQueueCreate(4, sizeof(uint8_t));
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  key_task_handle = osThreadNew(key_task, NULL, &key_task_attributes);
  led_task_handle = osThreadNew(led_task, NULL, &led_task_attributes);

  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  uint8_t buf_id = 0;
  HAL_StatusTypeDef ret = HAL_UART_Receive_IT(&huart1, &g_rx_byte, 1);
  log_i("[V1] StartDefaultTask ready, uart_it_ret=%d", ret);

  /* Infinite loop */
  for(;;)
  {
    if (pdPASS == xQueueReceive(uart_rx_queue, &buf_id, portMAX_DELAY))
    {
      uint8_t *p_buf = (0 == buf_id) ? g_uart_buf_a : g_uart_buf_b;
      char str_buf[UART_AB_BUF_SIZE + 1] = {0};

      for (uint8_t i = 0; i < UART_AB_BUF_SIZE; i++)
      {
        str_buf[i] = (p_buf[i] >= 0x20 && p_buf[i] <= 0x7E) ? (char)p_buf[i] : '.';
      }
      log_i("[V1] Buffer %c full: %s", (0 == buf_id) ? 'A' : 'B', str_buf);
    }
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
 * @brief  串口接收完成中断回调（V1 单字节中断 + A-B Buffer 切换）
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    if (0 == g_active_buf)
    {
      g_uart_buf_a[g_rx_idx++] = g_rx_byte;
    }
    else
    {
      g_uart_buf_b[g_rx_idx++] = g_rx_byte;
    }

    if (g_rx_idx >= UART_AB_BUF_SIZE)
    {
      uint8_t full_id = g_active_buf;
      BaseType_t xHigherPriorityTaskWoken = pdFALSE;

      g_active_buf = (0 == g_active_buf) ? 1 : 0;
      g_rx_idx = 0;

      xQueueSendFromISR(uart_rx_queue, &full_id, &xHigherPriorityTaskWoken);
      portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }

    HAL_UART_Receive_IT(&huart1, &g_rx_byte, 1);
  }
}

/**
 * @brief  串口错误中断回调（如 ORE 溢出错误时自动恢复接收）
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    HAL_UART_Receive_IT(&huart1, &g_rx_byte, 1);
  }
}

/**
 * @brief  FreeRTOS任务--按键处理
 * @note   	- 判断长按还是短按 
 *  		- 计算下降沿和上升沿的差值判断，进行按键处理
 */
void key_task(void *argument)
{
	key_event_t 	key_event 		= KEY_EVENT_NONE; 	// 按键触发事件
	key_irq_edge_t 	irq_event; 							// 触发边沿结构体	
	key_irq_edge_t 	*p_irq_event 	= NULL;				// 触发边沿接收指针	

	uint32_t falling_tick = 0;	// 按键按下时的时间  t1
	uint32_t diff_tick    = 0;  // 时间差值			t2-t1
	
	uint8_t edge_state 	  = 0; 	// 按键按下状态 （0-未记录、1-按下、等待松开）

	for (;;)
	{
		if (pdPASS == xQueueReceive(key_irq_queue, &p_irq_event, portMAX_DELAY))
		{
			irq_event = *p_irq_event;
			if (KEY_EDGE_RISING 		== irq_event.edge_now)	// 按键松开
			{
				if (1 == edge_state)
				{
					diff_tick 	= irq_event.edge_tick - falling_tick;
					edge_state 	= 0;

					// a. 小于10ms判断为按键抖动
					if (diff_tick < 10)
					{
						continue;
					}
					// b. 10ms~1000ms为短按
					else if ((diff_tick >= 10) && (diff_tick < key_wait_time))
					{
						key_event = KEY_SHORT_PRESS;
					}
					// c. 大于1000ms为长按
					else if (diff_tick >= key_wait_time)
					{
						key_event = KEY_LONG_PRESS;
					}

					// 发送队列
					if (pdPASS == xQueueSend(key_event_queue, &key_event, 0))
					{
						printf_debug("send queue\r\n");
					}
				}
			}
			else if (KEY_EDGE_FALLING 	== irq_event.edge_now)	// 按键按下
			{
				falling_tick 	= irq_event.edge_tick;
				edge_state 		= 1;
			}
		}

		osDelay(10);
	}
}

/**
 * @brief  FreeRTOS任务--LED控制
 * @note   - 处理按键短按和长按事件
 */
void led_task(void *argument)
{
	key_event_t key_event_led = KEY_EVENT_NONE;
	for (;;)
	{
		xQueueReceive(key_event_queue, &key_event_led, portMAX_DELAY);
		printf_debug("led_task rx data\r\n");
		if (KEY_SHORT_PRESS == key_event_led)		// 按键短按
		{
			led_flicker(1);
		}
		else if (KEY_LONG_PRESS == key_event_led)	// 按键长按
		{
			led_flicker(10);
		}

		osDelay(10);
	}
}


/* USER CODE END Application */

