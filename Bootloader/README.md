# Bootloader 工程配置说明

本工程位于 `Bootloader/bl_app/`（MCU：`STM32F411CEUx`，512 KB Flash / 128 KB SRAM），采用整扇区对齐分区方案（BL 128 KB + APP 384 KB）。

## CubeMX 核心配置

1. `RCC`：HSI → PLL `100 MHz`
2. `SYS`：`Debug = Serial Wire`（`SW`）
3. `USART1`：`Asynchronous`，`115200-8-N-1`（`PA9` TX / `PA10` RX），在 `usart.c` 重定向 `fputc`
4. `GPIO`：`PC13` 蓝灯（低电平点亮），上电快闪 3 次提示进入 Bootloader，若无合法 APP 则慢闪告警

## Keil 魔术棒配置（`Options for Target`）

1. `Target`：
   - **必须勾选 `Use MicroLIB`**（否则 `printf` 重定向卡死或无输出）
   - `IROM1`：`Start = 0x08000000`，`Size = 0x20000`（128 KB，覆盖 Sector 0 ~ 4）
   - `IRAM1`：`Start = 0x20000000`，`Size = 0x20000`（128 KB）
2. `Debug`：`J-LINK / J-TRACE Cortex` → Settings → `SW`、`Reset and Run`

## 核心跳转逻辑（`bl_app/Core/Src/main.c`）

- 宏定义 `APP_FLASH_ADDR = 0x08020000UL`，校验 APP 初始 `MSP` 在 `[0x20000000, 0x20020000]` 内，且 `Reset_Handler` 为奇数并落在 `[0x08020000, 0x08080000)` 内。
- 跳转前严格执行：等 `UART_FLAG_TC` 发完最后一字节 → `__disable_irq()` → 清 `SysTick` 与 `NVIC->ICER/ICPR` → `HAL_UART_DeInit` / `HAL_RCC_DeInit` → `__set_CONTROL(0)` + `__ISB()` → `__set_MSP(app_msp)` → 跳转 `Reset_Handler`。
- `bootloader_jump_skeleton.c` 保留作 20% 核心代码盲写练习骨架。
