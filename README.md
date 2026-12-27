# t09-02-sct

第九阶段第二节：STM32F411CEUx `.sct` 分散加载实战，对比函数在 Flash 与 SRAM 中执行的真实耗时。

- `own_sct_V1.sct`：在 `LR_IROM1 / RW_IRAM1` 中放置 `*.o (myram)`，新增 `LR_IROM2 / ER_IROM2 (0x08070000)` 放置 `*.o (myflash)`。
- `freertos.c`：使用 `__attribute__((used, section("myflash" / "myram")))` 将测试函数分配至 Flash 与 SRAM，循环调用 1000 万次并通过 USART1（115200）打印耗时。
- 实测地址（`.map`）：`flash_function=0x08001c85`、`flash_function_pre=0x08070001`、`sram_function=0x2000000f`、`call_sram_func_time_record=0x20000011`。
- 实测耗时（100 MHz，`FLASH_LATENCY_3`）：
  - **ART 全开**（默认）：Flash `1705~1706 ms` / SRAM `2307 ms`（Flash 快 ~26%）
  - **ART 全关**：Flash `3514~3515 ms` / SRAM `3313 ms`（SRAM 快 ~5.7%）
