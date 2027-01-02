/******************************************************************************
 * Copyright (C) 2024 EternalChip, Inc.(Gmbh) or its affiliates.
 * 
 * All Rights Reserved.
 * 
 * @file my_main.c
 * 
 * @par dependencies 
 * 
 * - my_main.h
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
#include "my_main.h"
#include <string.h>

/**
 * @brief Copy the memory from the source to the destination.
 * 
 * @param[in] src The source address.
 * @param[in] dst The destination address.
 * @param[in] size The size of the memory to be copied.
 */
void copy_memory(uint32_t *src, uint32_t *dst, uint32_t size)
{
    if (src == NULL || dst == NULL) {
        return;
    }

    uint32_t *src_ptr = (uint32_t *)src;
    uint32_t *dst_ptr = (uint32_t *)dst;
    uint32_t *end_ptr = (uint32_t *)(src + size);

    // Copy the memory from the source to the destination.
    while(src_ptr < end_ptr)
    {
        *dst_ptr = *src_ptr;
        src_ptr++;
        dst_ptr++;
    }
}

/**
 * @brief Zero initialize the memory.
 * 
 * @param[in] start_addr The start address of the memory to be zero initialized.
 * @param[in] size The size of the memory to be zero initialized.
 */
void zero_initialize(uint32_t *start_addr, uint32_t size)
{
    if (start_addr == NULL) {
        return;
    }

    uint8_t *current_ptr = (uint8_t *)start_addr;
    uint8_t *end_ptr = (uint8_t *)(start_addr + size - 16);

    while(current_ptr < end_ptr) {
        *current_ptr = 0;
        current_ptr++;
    }
}


__IO uint32_t VectorTable[48] __attribute__((used, section("myram")));
/**
 * @brief Copy the vector table from flash to RAM.
 * 
 * @note This function copies the first 48 entries of the vector table from flash to RAM,
 *       then updates the Vector Table Offset Register (VTOR) to point to the new location.
 *       Interrupts are temporarily disabled during the VTOR update.
 * 
*/
void vector_to_ram(void)
{
    for (uint8_t i = 0; i < 48; i++) {
        VectorTable[i] = *(__IO uint32_t *)(0x08000000 + (i << 2));
    }
    __disable_irq();
    SCB->VTOR = 0x20000000;
    __enable_irq();
}

