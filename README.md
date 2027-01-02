# t09-04-systemview

第九阶段第四节：在 `t06-02-adc_mutex`（STM32F411CEUx，FreeRTOS V10.3.1）上移植 SEGGER SystemView V3.60d，实时可视化任务调度、互斥锁优先级继承与中断耗时。

- `adc/Middlewares/Third_Party/SystemView/`：移植 V3.60d 源码，设 `RTT_USE_ASM=0` 适配 ARMCC V5，扩 `BUFFER_SIZE=4096`，修 `ICSR & 0x1FFu` 掩码识别 `DMA2_Stream0 (#72)`。
- `adc/Core/Src/main.c`：在 `SystemClock_Config()` 之后调用 `SEGGER_SYSVIEW_Conf()`（确保 DWT 基准为 100 MHz）。
- `docs/`：含全景原理图、`t09-04-adc-dma.SVDat` 录制文件（23.12 s / 173,660 事件 / 0 Overflow）与 `osDelay(5)` 对照实拍图。
