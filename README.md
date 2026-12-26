# t08-02-ota

第八阶段第二节：基于 STM32F411CEUx 实现串口 Ymodem-1K + AES-256-CBC 加密双区 OTA 升级框架。

- **Flash 分区**：Bootloader `0x08000000`（32KB）+ APP Run `0x08008000`（96KB）+ APP Back `0x08020000`（128KB）
- **核心实现**：USART1 走 Ymodem 收密文写 Back、J-Link RTT 打日志、AES-256-CBC 解密搬运至 Run 并跳转
- **上板验证**：`V1.0-Factory` 加密升级至 `V2.0-OTA-AES256` 及硬复位持久化均已真机实测通过
