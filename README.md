# t09-01-cmbacktrace

第九阶段第一节：STM32F411CEUx FreeRTOS 移植 CmBacktrace，实现 HardFault 故障诊断、栈回溯与 `addr2line` 行号定位。

- `cmb_cfg.h`：`CMB_USE_RTT` 一键切换 J-Link RTT（`1`）/ USART1（`0`），已修复 RTT `%.*s` 与缓冲区截断。
- `tasks.c` / `FreeRTOS.h`：补齐 FreeRTOS 任务栈与任务名查询接口。
- 实测：开启 `DIV_0_TRP` 与 `-O0` 触发除零，`addr2line` 精确还原 `freertos.c:170 / :179 / :154`。
