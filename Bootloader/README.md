# Bootloader 工程配置说明

用 STM32CubeMX 在本目录下新建 `Bootloader` 工程（MCU：`STM32F411CEUx`），或直接从已有 `USART1` 工程复制一份改名。

## CubeMX 必配清单（80% 模板）

1. `RCC`：HSE / LSE 均选 `Crystal/Ceramic Resonator`，时钟树 HSE 25 MHz → PLL `100 MHz`
2. `SYS`：`Debug = Serial Wire`（`SW`）
3. `USART1`：`Asynchronous`，`115200-8-N-1`（`PA9` TX / `PA10` RX）
4. `Project Manager`：
   - Toolchain：`MDK-ARM V5`
   - Code Generator：勾选 `Generate peripheral initialization as a pair of '.c/.h' files per peripheral`

## Keil 魔术棒必配清单

1. `Target`：
   - **必须勾选 `Use MicroLIB`**（否则 `printf` 重定向无输出）
   - `IROM1`：`Start = 0x08000000`，`Size = 0x19000`（教程版）或 `0x08000`（32 KB 对齐版）
2. `Debug`：`J-LINK / J-TRACE Cortex` → Settings → `SW`、`Reset and Run`
3. `Listing`（可选）：`Select Folder for Listings` 改到当前工程目录，双击工程名即可看 `.map`

## 20% 核心代码练习

先自己盲写 `bootloader_jump_skeleton.c` 中的 5 个 `TODO`，理解透再搬进 `main.c` 的 `USER CODE` 区：

- 记得先打印完 `bootloader running...`（或等 `UART_FLAG_TC` 发送完成），再调 `DisablePeripherals()` 和 `__disable_irq()`！
- 如果 APP 用到了 FreeRTOS，跳转前**额外**关 `SysTick`（`CTRL/LOAD/VAL = 0`）并执行 `__set_CONTROL(0)` 切回 `MSP`。
