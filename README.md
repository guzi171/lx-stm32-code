# t10-03-mpu6050

第十阶段 10-8～10-11：MPU6050 六轴传感器桥接驱动开发（硬件 IIC + DMA + 外部中断回调注册 + 中断上半部耗时优化）。

- `mpu6050_demo/BSP/mpu6050/`：寄存器映射、`bsp_mpuxxx_driver`（硬件 I2C/DMA 与回调注册解耦）、`bsp_mpuxxx_handler` 与修复空指针/零长度防护的 `circular_buffer`。
- `mpu6050_demo/Core/Src/freertos.c` & `stm32f4xx_it.c`：在 STM32F411CEUx 上通过 `EXTI->SWIER` 软件触发中断 + `DWT->CYCCNT` 真机实测中断进入延迟与 4 种 ISR 通知方式耗时。
- `tests/swut_mpu6050/`：自包含宿主机 SWUT（含 `elog.h` 桩，5/5 PASS）；`docs/` 含 `.excalidraw` 手绘白板、`.drawio` 架构图、`.mindmap` 思维导图及 DWT 基准图；无实物 MPU6050，实机六轴采样待接实物复测。
