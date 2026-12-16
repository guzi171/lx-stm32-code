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
#define RING_BUF_SIZE 64    // V2 环形缓冲区大小（实际最多存 RING_BUF_SIZE - 1 字节）
#define FRAME_HEAD    0xFE  // V3 帧头
#define FRAME_TAIL    0xFF  // V3 帧尾
#define FRAME_MAX_LEN 32    // V3 单帧最大净荷长度

typedef enum
{
  PARSE_WAIT_HEAD = 0,      // 等待帧头 0xFE
  PARSE_RECV_DATA = 1,      // 接收有效数据，同时等待帧尾 0xFF
} parse_state_t;

typedef struct
{
  uint8_t buf[RING_BUF_SIZE];
  volatile uint16_t head; // 写指针（中断里移动）
  volatile uint16_t tail; // 读指针（任务里移动）
} ring_buf_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define key_wait_time 1000	// 按键判断为长按时间 (单位：毫秒)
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

/* V2 串口环形缓冲区与通知队列 */
ring_buf_t g_uart_ringbuf = {0};
uint8_t g_rx_byte = 0;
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
static int ringbuf_write(ring_buf_t *rb, uint8_t data);
static int ringbuf_read(ring_buf_t *rb, uint8_t *data);
static void uart_parse_byte(uint8_t byte);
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
  uart_rx_queue   = xQueueCreate(32, sizeof(uint8_t));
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
  uint8_t notify = 0;
  uint8_t ch = 0;
  HAL_StatusTypeDef ret = HAL_UART_Receive_IT(&huart1, &g_rx_byte, 1);
  log_i("[V3] StartDefaultTask ready, uart_it_ret=%d", ret);

  /* Infinite loop */
  for(;;)
  {
    if (pdPASS == xQueueReceive(uart_rx_queue, &notify, portMAX_DELAY))
    {
      /* 从环形缓冲区取出所有新到的字节，逐个喂给 V3 状态机解包 */
      while (0 == ringbuf_read(&g_uart_ringbuf, &ch))
      {
        uart_parse_byte(ch);
      }
    }
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
 * @brief  往环形缓冲区写入 1 个字节（由你填写 TODO 部分）
 * @retval 0: 写入成功, -1: 缓冲区已满
 */
static int ringbuf_write(ring_buf_t *rb, uint8_t data)
{
  /* TODO 1: 判满 —— 如果 (head + 1) % RING_BUF_SIZE 等于 tail，说明满了，直接 return -1; */
	if ((rb->head + 1) % RING_BUF_SIZE == rb->tail)
	{
		return -1;
	}
  /* TODO 2: 存数 —— 把 data 存入 rb->buf[rb->head] */
	// 判断不是满的
	rb->buf[rb->head] = data;  
  /* TODO 3: 移动指针 —— 让 rb->head 往后走 1 格并绕回（提示: (rb->head + 1) % RING_BUF_SIZE） */
	rb->head = (rb->head + 1) % RING_BUF_SIZE;
  return 0;
}

/**
 * @brief  从环形缓冲区读取 1 个字节（由你填写 TODO 部分）
 * @retval 0: 读取成功, -1: 缓冲区为空
 */
static int ringbuf_read(ring_buf_t *rb, uint8_t *data)
{
  /* TODO 1: 判空 —— 如果 head 等于 tail，说明空了，直接 return -1; */
	if (rb->head == rb->tail)
	{
		return -1;
	}
  /* TODO 2: 取数 —— 把 rb->buf[rb->tail] 赋值给 *data */
	*data = rb->buf[rb->tail];
  /* TODO 3: 移动指针 —— 让 rb->tail 往后走 1 格并绕回 */
	rb->tail = (rb->tail + 1) % RING_BUF_SIZE;
  return 0;
}

/**
 * @brief  打印 V3 状态机解出的一帧净荷数据（辅助函数，已写好）
 */
static void print_frame_hex(const uint8_t *buf, uint16_t len)
{
  char hex_str[FRAME_MAX_LEN * 3 + 1] = {0};
  uint16_t pos = 0;
  for (uint16_t i = 0; i < len && pos + 3 < sizeof(hex_str); i++)
  {
    pos += snprintf(&hex_str[pos], sizeof(hex_str) - pos, "%02X ", buf[i]);
  }
  log_i("[V3] Frame OK (%d bytes): %s", len, hex_str);
}

/**
 * @brief  V3 状态机逐字节解包（帧头 0xFE，帧尾 0xFF，由你填写 TODO 部分）
 */
static void uart_parse_byte(uint8_t byte)
{
  static parse_state_t s_state = PARSE_WAIT_HEAD;
  static uint8_t s_frame_buf[FRAME_MAX_LEN] = {0};
  static uint16_t s_len = 0;

  switch (s_state)
  {
    case PARSE_WAIT_HEAD:
      /* TODO 1: 如果收到帧头 (byte == FRAME_HEAD)，就清零 s_len 并把 s_state 切到 PARSE_RECV_DATA */
	  	if (byte == FRAME_HEAD)
		{
			s_len = 0;
			s_state = PARSE_RECV_DATA;
		}

      break;

    case PARSE_RECV_DATA:
      /* TODO 2:
       * - 如果 byte == FRAME_TAIL：说明一帧收完了，调用 print_frame_hex(s_frame_buf, s_len); 然后把 s_state 切回 PARSE_WAIT_HEAD
       * - 否则如果 s_len < FRAME_MAX_LEN：把 byte 存进 s_frame_buf[s_len++]
       * - 否则（超长保护）：把 s_len 清零，s_state 切回 PARSE_WAIT_HEAD
       */
		if (byte == FRAME_TAIL)
		{
			print_frame_hex(s_frame_buf, s_len); 
			s_state = PARSE_WAIT_HEAD;
		}
		else if (s_len < FRAME_MAX_LEN)
		{
			s_frame_buf[s_len++] = byte;
		}
		else
		{
			s_len = 0;
			s_state = PARSE_WAIT_HEAD;
		}

      break;

    default:
      s_state = PARSE_WAIT_HEAD;
      break;
  }
}

/**
 * @brief  串口接收完成中断回调（V2 单字节中断 -> 写入环形缓冲区 -> 通知任务）
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    if (0 == ringbuf_write(&g_uart_ringbuf, g_rx_byte))
    {
      uint8_t notify = 1;
      BaseType_t xHigherPriorityTaskWoken = pdFALSE;
      xQueueSendFromISR(uart_rx_queue, &notify, &xHigherPriorityTaskWoken);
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

