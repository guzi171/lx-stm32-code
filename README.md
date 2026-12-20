# t07-02-usart_protocol

第七阶段第二小节（中阶）：基于 `t07-01-usart`（`35a3f05`）保留底层 `DMA_CIRCULAR`（32B）+ 半满/全满/空闲三中断 + 环形缓冲区（64B）+ 队列通知链路，将协议解包升级为 **4 状态机 + 2B 大端包长 + 动态内存管理**，彻底解决数据包含 `0xFE`/`0xFF` 时的透传截断问题。

## 协议格式

```text
[0xFE] + [LEN_H LEN_L (2B 大端)] + [DATA (len 字节, 支持透传 0xFE/0xFF)] + [CHECKSUM (1B)] + [0xFF]
```

- 校验范围：`(LEN_H + LEN_L + DATA...) & 0xFF`
- 包长限制：`1 <= len <= 256`（`FRAME_MAX_LEN`），异常包长直接丢弃防爆堆
- 内存管理：`pvPortMalloc(len)` 按包长动态申请（判 `NULL`），收尾无论成败均 `vPortFree` 并置 `NULL`
- 栈安全：`print_frame_hex()` 按每行 16B 分段打印，避免占用 `defaultTask` 512B 任务栈

## 文件说明

- `usart/`：STM32F411CEUx Keil 工程（`UV4.exe` 编译 `0 Error(s), 0 Warning(s)`）
- `7-2-代码流程图.drawio`：4 状态机 `uart_parse_byte()` 泳道流程图
- `7-2-总体架构与知识点.md`：整体知识结构、数据流、帧格式表与测试用例

## 上板实测结果（2026-12-20，J-Link RTT Viewer）

- `FE 00 03 11 22 33 69 FF` → `[7-2] Frame OK (3 bytes): 11 22 33`
- `FE 00 03 11 FF 33 46 0F` → `[7-2] Tail ERR! got=0x0F`
- `FE 00 03 11 FF 33 46 FF` → `[7-2] Frame OK (3 bytes): 11 FF 33`（`0xFF` 透传通过）
- `FE 00 00 00 FF` → `[7-2] Bad length: 0 (valid: 1~256)`
- `FE FF FF 00 FF` → `[7-2] Bad length: 65535 (valid: 1~256)`
- 异常后重发 `FE 00 03 11 22 33 69 FF` → `[7-2] Frame OK (3 bytes): 11 22 33`（正常恢复）
