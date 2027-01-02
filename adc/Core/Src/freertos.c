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
#include <stdio.h>	// printf
#include <stdlib.h>	// malloc free
#include <string.h>	// memset memcpy strlen

#include "queue.h"
#include "semphr.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define BUFFER_SIZE	1

uint32_t *buffer1 = NULL;
uint32_t *buffer2 = NULL;

QueueHandle_t xQueue1 = NULL;
QueueHandle_t xQueue2 = NULL;

uint32_t dma_block = 0;	// 0-buffer1    1-buffer2 (adc块)


SemaphoreHandle_t xMutex = NULL;
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
extern ADC_HandleTypeDef hadc1;
extern volatile uint8_t g_dma_isr_yield_reported;
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};

osThreadId_t adcTaskHandle;
const osThreadAttr_t adcTask_attributes = {
  .name = "adcTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void AdcDefaultTask(void *argument);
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
	xMutex = xSemaphoreCreateMutex();
	if (NULL == xMutex)
	{
		printf("create mutex fail\r\n");
		return ;
	}

	xQueue1 = xQueueCreate(10, sizeof(uint32_t));
	if (NULL == xQueue1)
	{
		printf("create queue1 fail\r\n");
		return ;
	}
	
	xQueue2 = xQueueCreate(10, sizeof(uint32_t));
	if (NULL == xQueue2)
	{
		printf("create queue2 fail\r\n");
		return ;
	}
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);
  adcTaskHandle = osThreadNew(AdcDefaultTask, NULL, &adcTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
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

// V1--申请4字节的内存
	buffer1 = (uint32_t *)malloc(sizeof(uint32_t) * BUFFER_SIZE);
	buffer2 = (uint32_t *)malloc(sizeof(uint32_t) * BUFFER_SIZE);

	if (NULL == buffer1)
	{
		printf("create buffer1 fail\r\n");
		return ;
	}
	if (NULL == buffer2)
	{
		printf("create buffer2 fail\r\n");
		return ;
	}
	printf("buffer1 and buffer2 create succed\r\n");

	memset(buffer1, 0xff, sizeof(uint32_t) * BUFFER_SIZE);
	memset(buffer2, 0xff, sizeof(uint32_t) * BUFFER_SIZE);

// V2--打印查看
	printf("buffer1 = 0x%x  buffer2 = 0x%x \r\n", 
		buffer1,
		buffer2
	);
	printf("buffer1[0] = 0x%X, buffer2[0] = 0x%X\r\n",
		buffer1[0],
        buffer2[0]);



	// 启动ADC转换
	// &hadc1  : adc句柄地址
	// buffer1 : dma搬运数据地址
	// BUFFER_SIZE : 搬运多少数据项
	if (HAL_OK != HAL_ADC_Start_DMA(&hadc1, buffer1, BUFFER_SIZE))
	{
		printf("adc dma failed\r\n");
		return ;
	}

// V3--实现队列脚手架
	// xQueue1 = xQueueCreate(10, sizeof(uint32_t));
	// if (NULL == xQueue1)
	// {
	// 	printf("create queue fail\r\n");
	// 	return ;
	// }

	// uint32_t send_test1 = 123;
	// BaseType_t xRx_Status1 = xQueueSendToBack(xQueue1, &send_test1, 0);
	// printf("xRx_Status1:%d\r\n", xRx_Status1);
	
	// uint32_t rx_test1 = 456;
	// BaseType_t xRx_Status2 = xQueueReceive(xQueue1, &rx_test1, 0);
	// printf("xRx_Status2:%d\r\n", xRx_Status2);
	
	// printf("rx_test1:%d\r\n", rx_test1);




  /* Infinite loop */
  for(;;)
  {
//	  printf("hello world\r\n");

	uint32_t rx_test2 = 0;
	if (pdPASS == xQueueReceive(xQueue1, &rx_test2, portMAX_DELAY))
	{
		if (0xEE == rx_test2)
		{
			printf("adc fail, err=0x%lx\r\n", hadc1.ErrorCode);
			continue;
		}

		if (0xAA == rx_test2)
		{
			// 1. peek检查队列2是否为空
			uint32_t peek_temp = 0;
			while (pdPASS == xQueuePeek(xQueue2, &peek_temp, 0))
			{
				osDelay(1);
			}

			// 2. 获取互斥锁（如果此时B还在处理，A任务阻塞，B任务触发优先级继承）
			xSemaphoreTake(xMutex, portMAX_DELAY);

			// 3. 切换DMA接收缓冲区
			uint32_t send_data = 0;
			BaseType_t switch_ok = pdFALSE;
			// 双缓冲区
			if (0 == dma_block)
			{
				if (HAL_OK == HAL_ADC_Start_DMA(&hadc1, buffer2, BUFFER_SIZE))
				{
					dma_block = 1;
					send_data = 1;
					switch_ok = pdTRUE;
				}
			}
			else if (1 == dma_block)
			{
				if (HAL_OK == HAL_ADC_Start_DMA(&hadc1, buffer1, BUFFER_SIZE))
				{
					dma_block = 0;
					send_data = 2;
					switch_ok = pdTRUE;
				}
			}

			// 4. 释放互斥锁
			xSemaphoreGive(xMutex);

			if (pdTRUE != switch_ok)
			{
				printf("adc dma switch fail\r\n");
				continue;
			}

			// 5. 发送块号到队列2
			xQueueSend(xQueue2, &send_data, portMAX_DELAY);
		}
	}
//	osDelay(1000);
  }
  /* USER CODE END StartDefaultTask */
}

void AdcDefaultTask(void *argument)
{
	uint32_t rx1 =0;
	
	char *name 					= "buffer0";
	uint32_t adc_value 			= 0;
	for(;;)
	{
		// 1. peek阻塞等待队列2
		xQueuePeek(xQueue2, &rx1, portMAX_DELAY);

		// 2. 拿互斥锁
		xSemaphoreTake(xMutex, portMAX_DELAY);

		// 3. 获取队列2的数据
		xQueueReceive(xQueue2, &rx1, 0);
	
		if (1 == rx1)
		{
			name      = "buffer1";
			adc_value = buffer1[0];
		}
		else if (2 == rx1)
		{
			name      = "buffer2";
			adc_value = buffer2[0];
		}
		
		uint32_t vpp = adc_value * 3300 / 4095;
		printf("name: %s  adc_value: %d  vpp: %d\r\n",name, adc_value, vpp);

		// 4. 释放互斥锁
		xSemaphoreGive(xMutex);
	}
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */


void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
	// printf("buffer = [%d]\r\n", buffer1[0]);

	BaseType_t xSend2 	= pdFALSE;
	uint32_t send2_flag = 0xAA; 	// 标志位

	xQueueSendToBackFromISR(xQueue1, &send2_flag, &xSend2);
	g_dma_isr_yield_reported = 1;
	portYIELD_FROM_ISR(xSend2);
}


void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
	BaseType_t xHigherPriorityTaskWoken = pdFALSE;
	uint32_t err_flag = 0xEE;

	xQueueSendToBackFromISR(xQueue1, &err_flag, &xHigherPriorityTaskWoken);
	g_dma_isr_yield_reported = 1;
	portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}



/* USER CODE END Application */

