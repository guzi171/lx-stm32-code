# t09-05-relocation

第九阶段第五节：STM32F411CEUx 自行实现 RW 段搬运与 ZI 段清零，理解 Load View 与 Execution View。

- `relocation_demo/Core/Src/freertos.c`：用 `uint8_t*` 实现 `my_relocate()`，避免参考代码 `uint32_t* + byte_size` 越界 4 倍及清零自身 `STACK` 的问题。
- `relocation_demo/MDK-ARM/startup_stm32f411xe.s`：`Reset_Handler` 改为 `SystemInit → my_relocate → main`。
- `docs/`：含内存布局图、实验 A/B/C 真机对照图及 NoteBoard 双图（`.drawio` + `.mindmap`）。
