/**
 * @file    bootloader_jump_skeleton.c
 * @brief   t08-01 Bootloader 核心跳转逻辑「20% 盲写骨架」
 * @note    本文件仅作学习练习模板，未加入 Keil 编译。
 *          按「二八分账」原则：先亲手补全 TODO 1 ~ TODO 5，再让 AI Review，最后合入 main.c。
 */

#include <stdint.h>
#include "main.h"

/* 扇区对齐方案（本项目采用）：BL 0x08000000 / 128KB，APP 0x08020000 / 384KB
 * 需与 BL 的 APP_FLASH_ADDR、APP 的 IROM1 Start、APP 的 SCB->VTOR 三处严格一致 */
#define APP_FLASH_ADDR    (0x08020000UL)

/* TODO 1：定义一个无参数、无返回值的函数指针类型 pFunction */
/* typedef ... pFunction; */

static void DisablePeripherals(void)
{
    /* TODO 2：关闭跳转前用到的外设、SysTick 与全局中断
     * 提示：
     *  - 若前面已 printf，务必等 UART 发送移位寄存器完成 (TC) 再 DeInit！
     *  - SysTick->CTRL / LOAD / VAL 清零
     *  - HAL_UART_DeInit(&huart1);
     *  - HAL_RCC_DeInit();（可选，APP 开头也会重配时钟）
     *  - __disable_irq();
     */
}

void JumpToApp(void)
{
    /* 1. 先输出 Bootloader 日志（必须在关 UART 之前完成） */
    /* printf("bootloader running...\r\n"); */
    /* HAL_Delay(5); */

    /* TODO 3：读取 APP_FLASH_ADDR 处的前 4 字节（初始 MSP），
     * 用 128 KB SRAM 掩码 0x2FFE0000 校验它是否落在 0x20000000 ~ 0x2001FFFF 之间 */
    /* if ( ... ) */
    {
        /* TODO 4：读取 Reset_Handler 地址（APP_FLASH_ADDR + 4），强转为函数指针 */
        /* uint32_t jumpAddr = ...; */
        /* pFunction jumpToApplication = ...; */

        DisablePeripherals();

        /* 若从 FreeRTOS BL 跳转，或为稳妥起见，切回 MSP 栈 */
        /* __set_CONTROL(0); */

        /* TODO 5：更新主栈指针 MSP 并调用复位函数完成 PC 跳转 */
        /* __set_MSP(...); */
        /* jumpToApplication(); */
    }
}
