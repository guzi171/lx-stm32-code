# t08-02-ota — STM32F411CEU6 加密 OTA 升级（Ymodem + AES-256-CBC + Run/Back 双区）

基于 WeAct STM32F411CEU6（512 KB Flash / 128 KB SRAM，HSE 25 MHz）实机复现的串口 Ymodem + AES-256-CBC 加密 OTA 升级双工程。

## 1. Flash 分区规划

| 区域 | 扇区 | 起始地址 | 大小 | 用途 |
| :--- | :--- | :--- | :--- | :--- |
| **Bootloader** | Sector 0 ~ 1 | `0x08000000` | `32 KB` (`0x08000`) | 标准库 Bootloader（Ymodem + AES-256-CBC + EasyLogger/RTT，实测 ~22.2 KB） |
| **APP Run 区** | Sector 2 ~ 4 | `0x08008000` | `96 KB` (`0x18000`) | 当前运行的明文 APP（HAL 库，向量表重定位 `SCB->VTOR = 0x08008000`） |
| **APP Back 区** | Sector 5 | `0x08020000` | `128 KB` (`0x20000`) | 串口 Ymodem 接收存放的 AES-256-CBC 密文升级包（`.mxxx`） |

## 2. 目录结构

- `Bootloader/`：STM32F411 标准库 Bootloader Keil 工程（`Bootloader/MDK-ARM/Bootloader.uvprojx`），`0 Error(s), 0 Warning(s)`
- `APP/app/`：STM32F411 HAL 库 APP Keil 工程（`APP/app/MDK-ARM/02_LED.uvprojx`），自动通过 `fromelf` 生成 `.bin`，`0 Error(s), 0 Warning(s)`
- `tools/aes_encrypt_mxxx.py`：与课程《STM32串口ISP及文件加密工具》及 `AES.c` 100% 字节级兼容的 AES-256-CBC `.mxxx` 打包加密脚本
- `tools/ymodem_ota_send.py`：串口 Ymodem-1K 加密固件发送与升级后串口监听脚本
- `firmware/`：已构建好的实测固件（`bootloader.bin`、`app_v1_factory.bin`、`app_v2_ota.bin`、`app_v2_encrypted.mxxx`）

## 3. 工程关键修复（相对课程原版模板）

1. **修复 Ymodem 栈溢出**：将 `Ymodem_Receive()` 中 1029 字节 `packet_data` 移至静态 BSS 区，避免撑爆 1 KB 默认主栈。
2. **补齐 Ymodem CRC16 校验**：在 `Receive_Packet()` 中增加 `Cal_CRC16()` 核验，与包头 `seq + ~seq == 0xFF` 共同防错，并兼容文件大小后 `' '` 与 `'\0'` 分隔符。
3. **修复 Flash 擦写越界与标志残留**：修正 `Flash_erase()` 循环 `i < 12` 及 `addr + size - 1` 边界，写入前清除全部 Flash 错误标志位。
4. **修复 AES-CBC IV 污染与跳转收尾**：`BackToApp()` 每次从常量拷贝 `iv_buf[16]` 避免重试时污染初始 IV；`JumpToApp()` 严格执行关中断 → 关 SysTick → 清 NVIC → 反初始化外设与时钟 → `SCB->VTOR` → `__set_MSP` → 跳转；调试日志走 J-Link RTT 与 Ymodem 串口（USART1）物理隔离。

## 4. 真机实测结果（WeAct STM32F411CEU6 + J-Link + COM3）

1. **出厂态启动**：烧录 `bootloader.bin`（`0x08000000`）与 `app_v1_factory.bin`（`0x08008000`），上电 2 秒窗口后自动跳转输出 `[APP V1.0-Factory] Running @ VTOR=0x08008000`。
2. **串口 Ymodem 加密升级**：复位后 `ymodem_ota_send.py` 发送 `'U'` 触发升级，1.11 秒内零重试发完 6 包（5,648 B `app_v2_encrypted.mxxx`）写入 Back 区；Bootloader 自动 AES-256-CBC 解密写入 Run 区并无缝跳转输出 `[APP V2.0-OTA-AES256] Running @ VTOR=0x08008000`。
3. **J-Link 逐字节硬件回读验证**：
   - `SCB->VTOR (0xE000ED08)` = `0x08008000`，`PC = 0x080084E6`
   - **Back 区（`0x08020000`, 5,648 B）** 与 `app_v2_encrypted.mxxx` **100% 逐字节一致**（SHA-256: `33B1216BEAB0843A51F4908AFE73E3BE8B33B71AE68E5FA715A96EE16C909C2E`）
   - **Run 区（`0x08008000`, 5,620 B）** 与 `app_v2_ota.bin` **100% 逐字节一致**（SHA-256: `6C692B7A5FE93A8586D0CC06C5F491D1AEBB8AB4168EE87CE240686752E3E430`）
   - 再次硬复位免触发直接启动 `V2.0-OTA-AES256`，升级结果持久化有效。
