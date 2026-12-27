#include "Boot_Manager.h"
#include "main.h"
#include "Flash.h"
#include "AES.h"
#include "elog.h"
#include <string.h>

uint8_t IsValidApp(void)
{
    uint32_t app_msp    = *(__IO uint32_t *)ApplicationAddress;
    uint32_t app_reset  = *(__IO uint32_t *)(ApplicationAddress + 4U);
    uint32_t reset_addr = app_reset & ~1UL; /* 去掉 Thumb 状态位 */

    /* 1. 初始 MSP 须落在 128KB SRAM 合法区间，且按 AAPCS 要求 8 字节对齐 */
    if ((app_msp <= 0x20000000UL) || (app_msp > 0x20020000UL) || ((app_msp & 0x7UL) != 0U))
    {
        return 0;
    }
    /* 2. 复位入口必须为 Thumb 指令（最低位=1），且落在 Run 分区 [0x08008000, 0x0801FFFF] */
    if (((app_reset & 0x1UL) == 0U) ||
        (reset_addr < ApplicationAddress) ||
        (reset_addr > (ApplicationAddress + APP_RUN_MAX_SIZE - 2U)))
    {
        return 0;
    }
    /* 注：向量检查仅作基本筛查，完整镜像防残缺仍需 CRC32/哈希校验 */
    return 1;
}

void JumpToApp(void)
{
    uint32_t jump_addr;
    pFunction Jump_To_Application;

    if (!IsValidApp())
    {
        log_e("JumpToApp aborted: invalid APP @ 0x%08lX (MSP=0x%08lX)",
              (unsigned long)ApplicationAddress,
              (unsigned long)(*(__IO uint32_t *)ApplicationAddress));
        return;
    }

    log_i("Jumping to APP @ 0x%08lX (MSP=0x%08lX, Reset=0x%08lX)",
          (unsigned long)ApplicationAddress,
          (unsigned long)(*(__IO uint32_t *)ApplicationAddress),
          (unsigned long)(*(__IO uint32_t *)(ApplicationAddress + 4U)));

    /* 等待串口最后一个字节彻底发完 */
    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
    {
    }

    /* 1. 关全局中断 */
    __disable_irq();

    /* 2. 关闭 SysTick */
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;

    /* 3. 清除所有 NVIC 中断使能与挂起标志 */
    for (uint32_t i = 0U; i < 8U; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    /* 4. 反初始化 Bootloader 使用的外设与时钟 */
    USART_Cmd(USART1, DISABLE);
    USART_DeInit(USART1);
    GPIO_DeInit(GPIOA);
    GPIO_DeInit(GPIOC);
    RCC_DeInit();

    /* 5. 重定位中断向量表到 APP 区 */
    SCB->VTOR = ApplicationAddress;
    __DSB();
    __ISB();

    /* 6. 读取复位向量、切 MSP 并跳转 */
    jump_addr = *(__IO uint32_t *)(ApplicationAddress + 4U);
    Jump_To_Application = (pFunction)jump_addr;
    __set_MSP(*(__IO uint32_t *)ApplicationAddress);
    Jump_To_Application();
}

int32_t app_size = 0;

static const unsigned char s_aes_iv[16] = {
    0x31,0x32,0x31,0x32,0x31,0x32,0x31,0x32,
    0x31,0x32,0x31,0x32,0x31,0x32,0x31,0x32
};
static const unsigned char s_aes_key[32] = {
    0x31,0x32,0x31,0x32,0x31,0x32,0x31,0x32,
    0x31,0x32,0x31,0x32,0x31,0x32,0x31,0x32,
    0x31,0x32,0x31,0x32,0x31,0x32,0x31,0x32,
    0x31,0x32,0x31,0x32,0x31,0x32,0x31,0x32
};

int8_t BackToApp(int32_t fl_size)
{
    uint32_t AppRunFlashDestination = ApplicationAddress;
    unsigned char iv_buf[16];
    unsigned char key_buf[32];
    const uint8_t *pu8_temp = (const uint8_t *)BackApplicationAddress;
    uint8_t Temp[16];
    uint8_t *pTemp = Temp;
    uint32_t readTime = 0U, readDataCount = 0U;
    uint32_t customLen = 0U;
    uint32_t AppSize = 0U;
    char customTag[9];

    if ((fl_size < 32) || ((uint32_t)fl_size > BACK_APP_MAX_SIZE))
    {
        log_e("BackToApp invalid encrypted size: %ld", (long)fl_size);
        return -1;
    }

    /* 每次解密都从只读常量拷贝 IV/Key，避免多次解密时 CBC 链污染初始 IV */
    memcpy(iv_buf, s_aes_iv, sizeof(iv_buf));
    memcpy(key_buf, s_aes_key, sizeof(key_buf));

    /* 解析第 0 块（16B）：4B customLen + 8B customTag + 4B AppSize */
    memcpy(pTemp, pu8_temp, 16);
    pu8_temp += 16;
    Aes_IV_key256bit_Decode(iv_buf, pTemp, key_buf);

    customLen = ((uint32_t)pTemp[3] << 24) | ((uint32_t)pTemp[2] << 16) |
                ((uint32_t)pTemp[1] << 8)  | (uint32_t)pTemp[0];
    memcpy(customTag, &pTemp[4], 8);
    customTag[8] = '\0';
    AppSize = ((uint32_t)pTemp[15] << 24) | ((uint32_t)pTemp[14] << 16) |
              ((uint32_t)pTemp[13] << 8)  | (uint32_t)pTemp[12];

    log_i("AES header decoded: customLen=%lu, tag='%s', AppSize=%lu bytes",
          (unsigned long)customLen, customTag, (unsigned long)AppSize);

    if ((AppSize == 0U) || (AppSize > APP_RUN_MAX_SIZE) || ((uint32_t)fl_size < (16U + AppSize)))
    {
        log_e("AES header check failed! AppSize=%lu, fl_size=%ld",
              (unsigned long)AppSize, (long)fl_size);
        return -1;
    }

    readDataCount = (AppSize + 15U) / 16U;

    /* 擦除 Run 区（0x08008000 起） */
    if (0U != Flash_erase(ApplicationAddress, readDataCount * 16U))
    {
        log_e("Flash_erase Run area failed!");
        return -1;
    }

    /* 逐 16 字节从 Back 区读取密文 -> AES-256-CBC 解密 -> 写入 Run 区并回读校验 */
    for (readTime = 0U; readTime < readDataCount; readTime++)
    {
        pTemp = Temp;
        memcpy(pTemp, pu8_temp, 16);
        pu8_temp += 16;
        Aes_IV_key256bit_Decode(iv_buf, pTemp, key_buf);

        for (uint8_t j = 0U; j < 16U; j += 4U)
        {
            uint32_t word_val = *(uint32_t *)pTemp;
            Flash_Write(AppRunFlashDestination, word_val);
            if (*(__IO uint32_t *)AppRunFlashDestination != word_val)
            {
                log_e("Flash verify mismatch @ 0x%08lX", (unsigned long)AppRunFlashDestination);
                return -1;
            }
            AppRunFlashDestination += 4U;
            pTemp += 4U;
        }
    }

    if (!IsValidApp())
    {
        log_e("Decrypted APP vector invalid! MSP=0x%08lX, Reset=0x%08lX",
              (unsigned long)(*(__IO uint32_t *)ApplicationAddress),
              (unsigned long)(*(__IO uint32_t *)(ApplicationAddress + 4U)));
        return -1;
    }

    log_i("BackToApp AES-256 decrypt & copy OK! (%lu bytes written to 0x%08lX)",
          (unsigned long)(readDataCount * 16U), (unsigned long)ApplicationAddress);
    return 0;
}
