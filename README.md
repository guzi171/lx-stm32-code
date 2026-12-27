# t09-03-ozone

第九阶段第三节：SEGGER Ozone 调试 WeAct STM32F411CEUx（FreeRTOS）实时变量观察与 HardFault 现场快照捕获。

- `ozone_demo/`：STM32F411CEUx（100 MHz，FreeRTOS）演示工程，在 `StartDefaultTask` 中开启 `SCB->CCR.DIV_0_TRP` 除零陷阱，每 200 ms 更新实时观察变量 `g_ozone_counter` / `g_ozone_wave`，计数满 15 次后调用 `ozone_fault_level1() → ozone_fault_level2()` 触发除零 `HardFault`。
- `t09-03-ozone.jdebug`：Ozone 工程脚本（`STM32F411CE`、`SWD 4 MHz`、`Cortex-M4F.svd`、`FreeRTOSPlugin_Cortex-M.js`、Watch 观察变量与 `HardFault_Handler` 断点）。
- `snapshots/t09-03-hardfault.jsnap`：Ozone V3.52b 真机捕获的完整 HardFault 调试快照（`141,105 B`，含 CPU/SCB 寄存器、目标内存、Watch 表达式、断点与控制台状态）。
- `docs/`：Ozone 自动弹出的 `Cortex-M HardFault Exception` 诊断实拍图（`HFSR=0x40000000 FORCED=1`、`UFSR=0x02000000 DIVBYZERO=1`、`PC=0x080020DA`）与主界全景实拍图（`Call Stack`、`FreeRTOS` 任务列表、`Watched Data`）。
