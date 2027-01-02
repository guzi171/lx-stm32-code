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
#include "i2c.h"
#include "elog.h"
#include "SEGGER_RTT.h"
#include "SEGGER_RTT_Conf.h"
#include "CAT_LOG.h"
#include "queue.h"
#include "semphr.h"
#include <stdio.h>

#include "bsp_mpuxxx_driver.h"
#include "bsp_mpuxxx_handler.h"

#include "unpack_task.h"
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
/*****************************************************************************/
extern bsp_mpuxxx_handler_t handler_instance;

extern iic_driver_interface_t iic_driver_interface;
#ifdef OS_SUPPORTING
extern yield_interface_t yield_interface;
extern os_interface_t os_interface;
#endif
extern delay_interface_t delay_interface;
extern timebase_interface_t timebase_interface;

extern circular_buffer_t circular_buf;
extern mpuxxx_handler_input_args_t mpu6050_input_args;

QueueHandle_t queue_handle = NULL;
TaskHandle_t notify_handle = NULL;

void (*pf_pin_interrupt_callback)(void *, void *) = NULL;
void (*pf_dma_interrupt_callback)(void *, void *) = NULL;

void callback_register(void (*callback)(void *, void *))
{
	pf_pin_interrupt_callback = callback;
}
void callback_register_dma(void (*callback)(void *, void *))
{
	pf_dma_interrupt_callback = callback;
}

// INT中断回调函数
#if 1
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	// INT test	
	HAL_GPIO_WritePin(INT_FUNC_GPIO_Port, INT_FUNC_Pin, GPIO_PIN_RESET); // PA2
	
	//log_i("HAL_GPIO_EXTI_Callback");

	if(NULL != pf_pin_interrupt_callback)
	{
		pf_pin_interrupt_callback(handler_instance.p_driver, NULL);
		/*
		log_i("mpu6050 data: \r\n accel_x : %f, accel_y : %f, accel_z : %f \r\n gyro_x : %f, gyro_y : %f, gyro_z : %f \r\n temperature : %f \r\n ax : %f, ay : %f, az : %f\r\n gx : %f, gy : %f, gz : %f\r\n",
			  mpu6050_data.accel_x_raw,
			  mpu6050_data.accel_y_raw,
			  mpu6050_data.accel_z_raw,
			  mpu6050_data.gyro_x_raw,
			  mpu6050_data.gyro_y_raw,
			  mpu6050_data.gyro_z_raw,
			  mpu6050_data.temperature,
			  mpu6050_data.ax,
			  mpu6050_data.ay,
			  mpu6050_data.az,
			  mpu6050_data.gx,
			  mpu6050_data.gy,
			  mpu6050_data.gz);
		*/
	}
	// INT test
	HAL_GPIO_WritePin(INT_FUNC_GPIO_Port, INT_FUNC_Pin, GPIO_PIN_SET); // PA2
}
#endif

// DMA完成回调函数
#if 1
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
	HAL_GPIO_WritePin(DMA_FUNC_GPIO_Port, DMA_FUNC_Pin, GPIO_PIN_RESET); // PA1
	if (hi2c == &hi2c2 && NULL != pf_dma_interrupt_callback)
	{
		pf_dma_interrupt_callback(handler_instance.p_driver, NULL);
	}
	HAL_GPIO_WritePin(DMA_FUNC_GPIO_Port, DMA_FUNC_Pin, GPIO_PIN_SET); // PA1
}
#endif

/*****************************************************************************/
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
void system_init_os(void);
void mpu6050_test(void);
void mpu6050_read_fifo(void);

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
	/* Start MPU6050 sensor tasks only when physical sensor is attached;
	   StartDefaultTask first runs EXTI->SWIER + DWT latency benchmark */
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
volatile uint8_t  g_irq_bench_active = 0U;
volatile uint32_t g_irq_bench_entry_cyc = 0U;
static volatile uint8_t  s_bench_done = 0U;
static volatile uint8_t  s_bench_mode = 0U;
static volatile uint8_t  s_bench_flag = 0U;
static volatile uint32_t s_bench_isr_cost_cyc = 0U;
static TaskHandle_t      s_bench_task = NULL;
static SemaphoreHandle_t s_bench_sem = NULL;
static QueueHandle_t     s_bench_queue = NULL;
static const uint8_t     s_dummy_pkt[14] = {0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x83,0x00,0x00,0x00,0x00};

void mpu6050_bench_isr_hook(void)
{
	uint32_t t0 = DWT->CYCCNT;
	BaseType_t woken = pdFALSE;
	if (0U == s_bench_mode)
	{
		s_bench_flag = 1U;
	}
	else if (1U == s_bench_mode)
	{
		vTaskNotifyGiveFromISR(s_bench_task, &woken);
	}
	else if (2U == s_bench_mode)
	{
		(void)xSemaphoreGiveFromISR(s_bench_sem, &woken);
	}
	else if (3U == s_bench_mode)
	{
		(void)xQueueSendFromISR(s_bench_queue, s_dummy_pkt, &woken);
	}
	s_bench_isr_cost_cyc = DWT->CYCCNT - t0;
	s_bench_done = 1U;
	(void)woken;
}

static void run_irq_latency_benchmark(void)
{
	const char *names[4] = {
		"GlobalFlag (volatile=1)",
		"TaskNotifyFromISR      ",
		"BinarySemaphoreFromISR ",
		"QueueSendFromISR (14B) "
	};
	uint8_t rx_pkt[14];
	uint32_t mode, i;

	/* Enable DWT CYCCNT @ 100 MHz */
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0U;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

	s_bench_task  = xTaskGetCurrentTaskHandle();
	s_bench_sem   = xSemaphoreCreateBinary();
	s_bench_queue = xQueueCreate(4, 14);

	printf("\r\n=== [T10-03] MPU6050 EXTI->SWIER + DWT Latency Benchmark (100 MHz) ===\r\n");
	printf("Mode                    | Entry(cyc) | ISR_Min | ISR_Avg | ISR_Max | Avg(us)\r\n");
	printf("------------------------+------------+---------+---------+---------+--------\r\n");

	g_irq_bench_active = 1U;
	for (mode = 0U; mode < 4U; mode++)
	{
		uint32_t sum_entry = 0U, sum_isr = 0U;
		uint32_t min_isr = 0xFFFFFFFFU, max_isr = 0U;
		const uint32_t iters = 100U;

		s_bench_mode = (uint8_t)mode;
		for (i = 0U; i < iters; i++)
		{
			uint32_t t_trig, entry_lat, isr_cost;
			s_bench_flag = 0U;
			s_bench_done = 0U;
			g_irq_bench_entry_cyc = 0U;
			s_bench_isr_cost_cyc = 0U;

			__HAL_GPIO_EXTI_CLEAR_IT(INT_Pin);
			t_trig = DWT->CYCCNT;
			EXTI->SWIER = INT_Pin;
			while (0U == s_bench_done) { __NOP(); }

			entry_lat = g_irq_bench_entry_cyc - t_trig;
			isr_cost  = s_bench_isr_cost_cyc;

			/* Drain RTOS objects before next iteration */
			if (1U == mode) { (void)ulTaskNotifyTake(pdTRUE, 0); }
			else if (2U == mode) { (void)xSemaphoreTake(s_bench_sem, 0); }
			else if (3U == mode) { (void)xQueueReceive(s_bench_queue, rx_pkt, 0); }

			sum_entry += entry_lat;
			sum_isr   += isr_cost;
			if (isr_cost < min_isr) min_isr = isr_cost;
			if (isr_cost > max_isr) max_isr = isr_cost;
		}
		{
			uint32_t avg_entry = sum_entry / iters;
			uint32_t avg_isr   = sum_isr / iters;
			printf("%s | %10lu | %7lu | %7lu | %7lu | %5.2f\r\n",
			       names[mode],
			       (unsigned long)avg_entry,
			       (unsigned long)min_isr,
			       (unsigned long)avg_isr,
			       (unsigned long)max_isr,
			       (double)avg_isr / 100.0);
		}
	}
	g_irq_bench_active = 0U;
	printf("=== Benchmark Done (100 iters/mode, HCLK=100 MHz, 100 cyc = 1.00 us) ===\r\n");
}

void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
	(void)argument;
	osDelay(50);
	run_irq_latency_benchmark();

	/* Check if physical MPU6050 responds on I2C2 (0x68 << 1 = 0xD0) */
	if (HAL_OK == HAL_I2C_IsDeviceReady(&hi2c2, 0xD0U, 2U, 20U))
	{
		printf("[Sys] MPU6050 detected on I2C2, starting handler & unpack tasks\r\n");
		xTaskCreate((TaskFunction_t)mpuxxx_handler_thread,
					"handler_thread", 1024, &mpu6050_input_args,
					osPriorityNormal1, &notify_handle);
		xTaskCreate((TaskFunction_t)unpack_task,
					"unpack_task", 1024, NULL,
					osPriorityNormal, NULL);
	}
	else
	{
		printf("[Sys] No physical MPU6050 on I2C2 (NACK), sensor tasks skipped\r\n");
	}

	for (;;)
	{
		osDelay(2000);
	}
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
	
/* USER CODE END Application */

