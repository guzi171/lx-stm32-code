# t08-01-bootloader

第八阶段第一节：基于 STM32F411CEUx 实现 Bootloader 与 APP 双工程整扇区对齐分区及跳转。

- **Flash 分区**：Bootloader `0x08000000`（128KB，S0~S4）+ APP `0x08020000`（384KB，S5~S7）
- **核心实现**：APP 向量表合法性校验、关外设/SysTick/NVIC、切 `MSP` 跳转及 APP 入口 `SCB->VTOR` 重定位
- **上板验证**：正常跳转与 APP 擦空拦截均已通过真机串口实测
