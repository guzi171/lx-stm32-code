/******************************************************************************
 * @file system_adaption.h
 * @brief System integration glue: binds STM32 HAL + FreeRTOS to LED Bridge
 *****************************************************************************/
#ifndef __SYSTEM_ADAPTION_H__
#define __SYSTEM_ADAPTION_H__

#include <stdio.h>
#include <stdint.h>
#include "cmsis_os.h"
#include "main.h"
#include "usart.h"
#include "gpio.h"
#include "queue.h"
#include "task.h"
#include "bsp_led_driver.h"
#include "bsp_led_handler.h"

#define INIT_PATTERN_SYSTEM ((uint8_t)0xEC)

extern bsp_led_handler_t handler_1;
extern bsp_led_driver_t  led1;
extern bsp_led_driver_t  led2;

led_status_t system_init_resources(void);
void Test_3(void);

#endif
