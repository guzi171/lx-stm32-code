# t09-01-cmbacktrace

第九阶段第一节：在 STM32F411CEUx FreeRTOS 工程中移植 CmBacktrace，实现 HardFault 自动故障诊断、栈回溯与 `addr2line` 行号定位（双模式：RTT / USART1）。

## 目录结构

- `cmbacktrace/`：Keil MDK-ARM 工程（基于 `t05-02-easylog_rtt`，输出 `cmbacktrace.axf`，优化等级 `-O0`）
- `tools/addr2line/`：官方 `addr2line.exe`（`win32` / `win64`）
- `docs/`：原理全景图及真机实测截图（RTT Viewer、`addr2line`、串口对照）

## 核心改动

1. **`cmb_cfg.h`**：新增 `#define CMB_USE_RTT 1` 一键切换 J-Link RTT（`1`）/ 串口 `USART1`（`0`），配置 `FREERTOS` + `CORTEX_M4` + `DUMP_STACK_INFO`。
2. **RTT 输出兼容**：`SEGGER_RTT_Conf.h` 放大 `BUFFER_SIZE_UP = 2048`、`SEGGER_RTT_PRINTF_BUFFER_SIZE = 256u`；`cmb_en_US.h` 与 `cm_backtrace.c` 将 `%.*s` 改为 `%s` 并补 `'\0'`。
3. **FreeRTOS 适配**：`tasks.c` 补齐 `uxSizeOfStack`、`vTaskStackAddr()`、`vTaskStackSize()`、`vTaskName()`；`FreeRTOS.h` 同步 `xSTATIC_TCB` 占位字段。
4. **故障接管与触发**：注释 `stm32f4xx_it.c/.h` 原 `HardFault_Handler`，由 `cmb_fault.S` 接管；`main.c` 开启 `SCB->CCR |= (1UL << 4)`（`DIV_0_TRP`）并调用 `cm_backtrace_init("cmbacktrace", "V1.0.0", "V1.0.0")`；`freertos.c` 在 `StartDefaultTask` 延时 1s 后触发 `fault_test_div0_outer() -> fault_test_div0_inner()` 除零测试。

## 实测定位

- 编译：`UV4.exe` `0 Error(s), 0 Warning(s)`
- 故障寄存器：`CFSR = 0x02000000`（`DIVBYZERO`）、`HFSR = 0x40000000`（`FORCED`）
- RTT 模式（`CMB_USE_RTT = 1`）：

```powershell
& "tools\addr2line\win64\addr2line.exe" -e "cmbacktrace\MDK-ARM\key_short_long_press\cmbacktrace.axf" -afpiC 080047a0 080047d2 08002084
```

```text
0x080047a0: fault_test_div0_inner at ../Core/Src/freertos.c:170
0x080047d2: fault_test_div0_outer at ../Core/Src/freertos.c:179
0x08002084: StartDefaultTask      at ../Core/Src/freertos.c:154
```
