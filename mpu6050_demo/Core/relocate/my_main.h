/******************************************************************************
 * Copyright (C) 2024 EternalChip, Inc.(Gmbh) or its affiliates.
 * 
 * All Rights Reserved.
 * 
 * @file my_main.h
 * 
 * @par dependencies 
 * - stdio.h
 * - stdint.h
 * 
 * @author liu
 * 
 * @brief Provide the function of remove RW data and ZI data from the flash to the RAM.
 * 
 * Processing flow:
 * 
 * call directly.
 * 
 * @version V1.0 2024-11-30
 *
 * @note 1 tab == 4 spaces!
 * 
 *****************************************************************************/
 #include "stm32f4xx_hal.h"
#include <stdint.h>

void copy_memory(uint32_t *src, uint32_t *dst, uint32_t size);
void zero_initialize(uint32_t *start_addr, uint32_t size);
void vector_to_ram(void);
