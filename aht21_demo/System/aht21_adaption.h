/******************************************************************************
 * @file aht21_adaption.h
 * @brief Binds STM32F411 Soft-I2C (PB13/PB14) & FreeRTOS to AHT21 Handler
 *****************************************************************************/
#ifndef __AHT21_ADAPTION_H__
#define __AHT21_ADAPTION_H__

#include "bsp_aht21_handler.h"

extern bsp_aht21_handler_t g_aht21_handler;

aht21_status_t aht21_system_init(void);

#endif
