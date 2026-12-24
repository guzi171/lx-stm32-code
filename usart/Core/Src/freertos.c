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
#define DMA_RX_BUF_SIZE 32  // V5 DMA 循环接收缓冲区大小（半满 16，全满 32）
#define FRAME_HEAD    0xFE  // 帧头
#define FRAME_TAIL    0xFF  // 帧尾
#define FRAME_MAX_LEN    256   // 7-2 单帧最大数据长度（防止异常包长撑爆堆内存）
#define FRAME_TIMEOUT_MS 100   // 半包超时复位时间（防止断包导致动态内存泄漏）

typedef enum
{
  STATE_WAIT_HEAD = 0,       // 1. 等待帧头 0xFE
  STATE_READ_LEN = 1,        // 2. 读取 2B 大端包长并申请动态内存
  STATE_READ_DATA = 2,       // 3. 按包长接收数据（支持透传 0xFE/0xFF）
  STATE_READ_CHECK_TAIL = 3, // 4. 读取 1B 校验和并检查帧尾 0xFF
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

/* V5 DMA 循环接收缓冲区 + 环形缓冲区 + 通知队列 + ISR 错误计数（任务层打印） */
uint8_t g_dma_rx_buf[DMA_RX_BUF_SIZE] = {0};
ring_buf_t g_uart_ringbuf = {0};
QueueHandle_t uart_rx_queue = NULL;
volatile uint32_t g_ringbuf_overflow_cnt = 0;
volatile uint32_t g_uart_notify_err_cnt = 0;
volatile uint32_t g_uart_dma_err_cnt = 0;
static volatile uint16_t s_dma_old_pos = 0;
static volatile uint8_t s_uart_need_reset = 0;
static volatile uint8_t s_uart_dma_restart_needed = 0;

/* 7-2 协议解析状态（模块级，便于任务层做半包超时释放） */
static parse_state_t s_parse_state = STATE_WAIT_HEAD;
static uint8_t  s_len_cnt  = 0;
static uint8_t  s_len_hi   = 0;
static uint16_t s_data_len = 0;
static uint16_t s_data_idx = 0;
static uint8_t  s_calc_sum = 0;
static uint8_t  s_recv_sum = 0;
static uint8_t  s_tail_cnt = 0;
static uint8_t *s_parse_buf = NULL;
static uint32_t s_last_byte_tick = 0;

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
void key_task(void *argument);
void led_task(void *argument);
static int ringbuf_write(ring_buf_t *rb, uint8_t data);
static int ringbuf_read(ring_buf_t *rb, uint8_t *data);
static void uart_parse_byte(uint8_t byte);
static void uart_parse_reset(void);
static void uart_parse_timeout_check(void);
static HAL_StatusTypeDef uart_dma_restart(void);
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
  configASSERT(key_event_queue != NULL);
  configASSERT(key_irq_queue != NULL);
  configASSERT(uart_rx_queue != NULL);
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

  if (uart_rx_queue == NULL)
  {
    log_e("[7-2] uart_rx_queue create failed!");
    for(;;)
    {
      osDelay(1000);
    }
  }

  HAL_StatusTypeDef ret = uart_dma_restart();
  if (ret != HAL_OK)
  {
    s_uart_dma_restart_needed = 1;
    log_e("[7-2] Initial HAL_UARTEx_ReceiveToIdle_DMA failed, ret=%d", ret);
  }
  else
  {
    log_i("[7-2] StartDefaultTask ready, uart_dma_ret=%d", ret);
  }

  /* Infinite loop */
  for(;;)
  {
    if (s_uart_dma_restart_needed)
    {
      osDelay(100);
      ret = uart_dma_restart();
      if (ret == HAL_OK)
      {
        s_uart_dma_restart_needed = 0;
        log_i("[7-2] DMA receive restarted OK");
      }
      else
      {
        g_uart_dma_err_cnt++;
      }
      continue;
    }

    if (pdPASS == xQueueReceive(uart_rx_queue, &notify, pdMS_TO_TICKS(50)))
    {
      if (s_uart_need_reset)
      {
        taskENTER_CRITICAL();
        g_uart_ringbuf.head = 0;
        g_uart_ringbuf.tail = 0;
        s_uart_need_reset = 0;
        taskEXIT_CRITICAL();
        uart_parse_reset();
        log_w("[7-2] stream interrupted (error/overflow), ringbuf & parser reset");
      }
      else
      {
        /* 从环形缓冲区取出所有新到的字节，逐个喂给 4 状态机解包 */
        while (0 == ringbuf_read(&g_uart_ringbuf, &ch))
        {
          uart_parse_byte(ch);
        }
      }
    }
    else if (s_uart_need_reset)
    {
      taskENTER_CRITICAL();
      g_uart_ringbuf.head = 0;
      g_uart_ringbuf.tail = 0;
      s_uart_need_reset = 0;
      taskEXIT_CRITICAL();
      uart_parse_reset();
      log_w("[7-2] stream interrupted (error/overflow), ringbuf & parser reset");
    }

    uart_parse_timeout_check();

    if (g_ringbuf_overflow_cnt > 0)
    {
      log_w("[7-2] ringbuf overflow count=%lu", (unsigned long)g_ringbuf_overflow_cnt);
      g_ringbuf_overflow_cnt = 0;
    }
    if (g_uart_notify_err_cnt > 0)
    {
      log_w("[7-2] uart_rx_queue full, dropped=%lu", (unsigned long)g_uart_notify_err_cnt);
      g_uart_notify_err_cnt = 0;
    }
    if (g_uart_dma_err_cnt > 0)
    {
      log_w("[7-2] HAL_UARTEx_ReceiveToIdle_DMA restart err=%lu", (unsigned long)g_uart_dma_err_cnt);
      g_uart_dma_err_cnt = 0;
    }
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
 * @brief  往环形缓冲区写入 1 个字节
 * @retval 0: 写入成功, -1: 缓冲区已满
 */
static int ringbuf_write(ring_buf_t *rb, uint8_t data)
{
	/* 空出一格法判满 */
	if ((rb->head + 1) % RING_BUF_SIZE == rb->tail)
	{
		return -1;
	}
	rb->buf[rb->head] = data;
	rb->head = (rb->head + 1) % RING_BUF_SIZE;
	return 0;
}

/**
 * @brief  从环形缓冲区读取 1 个字节
 * @retval 0: 读取成功, -1: 缓冲区为空
 */
static int ringbuf_read(ring_buf_t *rb, uint8_t *data)
{
	/* 判空 */
	if (rb->head == rb->tail)
	{
		return -1;
	}
	*data = rb->buf[rb->tail];
	rb->tail = (rb->tail + 1) % RING_BUF_SIZE;
	return 0;
}

/**
 * @brief  按行安全打印解出的一帧数据（每行最多 16 字节，避免占用过多任务栈）
 */
static void print_frame_hex(const uint8_t *buf, uint16_t len)
{
  char hex_str[16 * 3 + 1];
  uint16_t offset = 0;

  if (len <= 16)
  {
    uint16_t pos = 0;
    for (uint16_t i = 0; i < len; i++)
    {
      pos += snprintf(&hex_str[pos], sizeof(hex_str) - pos, "%02X ", buf[i]);
    }
    log_i("[7-2] Frame OK (%u bytes): %s", len, hex_str);
    return;
  }

  log_i("[7-2] Frame OK (%u bytes):", len);
  while (offset < len)
  {
    uint16_t chunk = (len - offset > 16) ? 16 : (len - offset);
    uint16_t pos = 0;
    for (uint16_t i = 0; i < chunk; i++)
    {
      pos += snprintf(&hex_str[pos], sizeof(hex_str) - pos, "%02X ", buf[offset + i]);
    }
    log_i("  [%03u] %s", offset, hex_str);
    offset += chunk;
  }
}

/**
 * @brief  复位解析状态机并释放动态内存（防泄漏 / 防野指针）
 */
static void uart_parse_reset(void)
{
  if (s_parse_buf != NULL)
  {
    vPortFree(s_parse_buf);
    s_parse_buf = NULL;
  }
  s_len_cnt     = 0;
  s_len_hi      = 0;
  s_data_len    = 0;
  s_data_idx    = 0;
  s_calc_sum    = 0;
  s_recv_sum    = 0;
  s_tail_cnt    = 0;
  s_parse_state = STATE_WAIT_HEAD;
}

/**
 * @brief  半包超时检测（超过 FRAME_TIMEOUT_MS 未收到后续字节则强制释放并复位）
 */
static void uart_parse_timeout_check(void)
{
  if (s_parse_state != STATE_WAIT_HEAD)
  {
    if ((HAL_GetTick() - s_last_byte_tick) >= FRAME_TIMEOUT_MS)
    {
      log_w("[7-2] Frame timeout, reset parser (state=%d)", s_parse_state);
      uart_parse_reset();
    }
  }
}

/**
 * @brief  7-2 四状态机逐字节解包
 * @note   帧格式: [0xFE] + [LEN_H LEN_L (2B大端)] + [DATA (len字节)] + [CHECKSUM (1B)] + [0xFF]
 *         校验范围: (LEN_H + LEN_L + DATA...) & 0xFF
 */
static void uart_parse_byte(uint8_t byte)
{
  s_last_byte_tick = HAL_GetTick();

  switch (s_parse_state)
  {
    case STATE_WAIT_HEAD:
      if (byte == FRAME_HEAD)
      {
        uart_parse_reset();
        s_parse_state = STATE_READ_LEN;
      }
      break;

    case STATE_READ_LEN:
      s_calc_sum += byte;
      if (s_len_cnt == 0)
      {
        s_len_hi  = byte;
        s_len_cnt = 1;
      }
      else
      {
        s_data_len = ((uint16_t)s_len_hi << 8) | byte;
        if (s_data_len == 0 || s_data_len > FRAME_MAX_LEN)
        {
          log_w("[7-2] Bad length: %u (valid: 1~%u)", s_data_len, FRAME_MAX_LEN);
          uart_parse_reset();
          break;
        }

        s_parse_buf = (uint8_t *)pvPortMalloc(s_data_len);
        if (s_parse_buf == NULL)
        {
          log_w("[7-2] pvPortMalloc(%u) failed!", s_data_len);
          uart_parse_reset();
          break;
        }

        s_data_idx    = 0;
        s_parse_state = STATE_READ_DATA;
      }
      break;

    case STATE_READ_DATA:
      /* 透传关键：无论 byte 是不是 0xFE/0xFF，只要没收满 s_data_len 都照常存入 */
      s_parse_buf[s_data_idx++] = byte;
      s_calc_sum += byte;
      if (s_data_idx >= s_data_len)
      {
        s_tail_cnt    = 0;
        s_parse_state = STATE_READ_CHECK_TAIL;
      }
      break;

    case STATE_READ_CHECK_TAIL:
      if (s_tail_cnt == 0)
      {
        s_recv_sum = byte;
        s_tail_cnt = 1;
      }
      else
      {
        if (byte != FRAME_TAIL)
        {
          log_w("[7-2] Tail ERR! got=0x%02X", byte);
        }
        else if (s_calc_sum != s_recv_sum)
        {
          log_w("[7-2] Checksum ERR! calc=0x%02X, recv=0x%02X", s_calc_sum, s_recv_sum);
        }
        else
        {
          print_frame_hex(s_parse_buf, s_data_len);
        }

        /* 无论校验成败都释放动态内存并置 NULL */
        uart_parse_reset();
      }
      break;

    default:
      uart_parse_reset();
      break;
  }
}

/**
 * @brief  中止旧 DMA 接收、清零位置游标并从缓冲起点重新启动
 */
static HAL_StatusTypeDef uart_dma_restart(void)
{
  (void)HAL_UART_AbortReceive(&huart1);
  s_dma_old_pos = 0;
  return HAL_UARTEx_ReceiveToIdle_DMA(&huart1, g_dma_rx_buf, DMA_RX_BUF_SIZE);
}

/**
 * @brief  V5 串口接收事件回调（DMA 半满 / 全满 / 串口空闲三中断均进入此函数）
 * @param  Size: DMA 当前已搬运到的位置 (1 ~ DMA_RX_BUF_SIZE)
 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance == USART1)
  {
    if (Size != s_dma_old_pos)
    {
      if (Size > s_dma_old_pos)
      {
        /* 情况 A（没绕回）：直接搬运 s_dma_old_pos ~ Size-1 */
        for (uint16_t i = s_dma_old_pos; i < Size; i++)
        {
          if (0 != ringbuf_write(&g_uart_ringbuf, g_dma_rx_buf[i]))
          {
            g_ringbuf_overflow_cnt++;
            s_uart_need_reset = 1;
          }
        }
      }
      else
      {
        /* 情况 B（已绕回头部）：先搬尾段 s_dma_old_pos ~ 末尾，再搬头段 0 ~ Size-1 */
        for (uint16_t i = s_dma_old_pos; i < DMA_RX_BUF_SIZE; i++)
        {
          if (0 != ringbuf_write(&g_uart_ringbuf, g_dma_rx_buf[i]))
          {
            g_ringbuf_overflow_cnt++;
            s_uart_need_reset = 1;
          }
        }
        for (uint16_t i = 0; i < Size; i++)
        {
          if (0 != ringbuf_write(&g_uart_ringbuf, g_dma_rx_buf[i]))
          {
            g_ringbuf_overflow_cnt++;
            s_uart_need_reset = 1;
          }
        }
      }

      s_dma_old_pos = (Size == DMA_RX_BUF_SIZE) ? 0 : Size;

      if (uart_rx_queue != NULL)
      {
        uint8_t notify = 1;
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if (pdPASS != xQueueSendFromISR(uart_rx_queue, &notify, &xHigherPriorityTaskWoken))
        {
          g_uart_notify_err_cnt++;
        }
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
      }
    }
  }
}

/**
 * @brief  串口错误中断回调（如 ORE 溢出错误时中止旧接收、清零位置游标并恢复 DMA）
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    s_uart_need_reset = 1;
    if (HAL_OK != uart_dma_restart())
    {
      g_uart_dma_err_cnt++;
      s_uart_dma_restart_needed = 1;
    }

    if (uart_rx_queue != NULL)
    {
      uint8_t notify = 1;
      BaseType_t xHigherPriorityTaskWoken = pdFALSE;
      (void)xQueueSendFromISR(uart_rx_queue, &notify, &xHigherPriorityTaskWoken);
      portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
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

