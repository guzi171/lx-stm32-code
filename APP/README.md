# APP 工程配置说明

用 STM32CubeMX 在本目录下新建 `APP` 工程（MCU：`STM32F411CEUx`），外设配置与 Bootloader 相同（HSE 25 MHz → 100 MHz、`SW`、`USART1` 115200 8N1）。

## Keil 魔术棒必配清单

1. `Target`：
   - **必须勾选 `Use MicroLIB`**（否则 `printf` 无输出）
   - `IROM1`：
     - 教程对照版：`Start = 0x08019000`，`Size = 0x67000`
     - 扇区对齐推荐版：`Start = 0x08008000`，`Size = 0x78000`
2. `Debug`：`J-LINK / J-TRACE Cortex` → Settings → `SW`
   - Flash Download 中确认选的是 **Erase Sectors**（**不要选 Erase Full Chip**，否则下载 APP 会把 `0x08000000` 的 Bootloader 擦掉！）
   - 提醒：若用教程版 `0x08019000`，只要 BL 体积 < 64 KB（只占用 S0~S3），Erase Sectors 只会擦除 S4~S7，不会擦到 BL。

## `main.c` 必改 3 行

```c
/* USER CODE BEGIN 1 */
/* 必须与 IROM1 Start 及 Bootloader 的 APP_FLASH_ADDR 严格一致 */
SCB->VTOR = FLASH_BASE | 0x19000;   /* 若用扇区对齐版，改为 0x8000 */
__enable_irq();                     /* 重新打开全局中断（BL 跳转前关了） */
/* USER CODE END 1 */
```

- 在 `main()` 的 `HAL_Init()` 前或 `SystemClock_Config()` 前，如果 BL 开了 PLL 或外设，建议稳妥做法：
  ```c
  HAL_DeInit();
  HAL_RCC_DeInit();
  ```
- `while (1)` 中周期性 `printf("APP helloworld!\r\n"); HAL_Delay(500);`
- **进阶核验**：试着注释掉 `SCB->VTOR` 那一行重新烧录 APP，观察 `HAL_Delay()` 是否卡死（SysTick 中断跑回 BL 的向量表里去了！）——做完这个对照实验，你就彻底吃透向量表偏移了。
