# APP 工程配置说明

本工程位于 `APP/app/`（MCU：`STM32F411CEUx`，512 KB Flash / 128 KB SRAM），与 Bootloader 严格按物理扇区整边界隔离（APP 占用 Sector 5 ~ 7，共 384 KB）。

## Keil 魔术棒配置（`Options for Target`）

1. `Target`：
   - **必须勾选 `Use MicroLIB`**（否则 `printf` 无输出）
   - `IROM1`：`Start = 0x08020000`，`Size = 0x60000`（384 KB，覆盖 Sector 5 ~ 7）
   - `IRAM1`：`Start = 0x20000000`，`Size = 0x20000`（128 KB）
2. `Debug`：`J-LINK / J-TRACE Cortex` → Settings → `SW`
   - Flash Download 确认选择 **Erase Sectors**（**不要选 Erase Full Chip**，避免下载 APP 时把 `0x08000000` 的 Bootloader 一并擦掉）。

## 核心入口代码（`app/Core/Src/main.c`）

```c
/* USER CODE BEGIN 1 */
/* 必须放在 HAL_Init() 之前，且与 IROM1 Start、BL 的 APP_FLASH_ADDR 严格一致 */
SCB->VTOR = 0x08020000UL;
__enable_irq(); /* Bootloader 跳转前关闭了全局中断，APP 重定位向量表后重新开启 */
/* USER CODE END 1 */
```

- `while (1)` 每 500 ms 翻转蓝灯并串口打印 `[APP] helloworld! VTOR=0x08020000, tick=...`。
- **对照验证**：若注释 `SCB->VTOR = 0x08020000UL;`，程序会在 `HAL_Delay()` 卡死（`SysTick` 中断会查回 Bootloader 的旧向量表）。
