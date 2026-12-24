# t08-01-bootloader（第八阶段 8-1：Bootloader 初探与实现）

> 硬件平台：WeAct STM32F411CEUx（512 KB Flash / 128 KB SRAM，HSE 25 MHz → 100 MHz）  
> 分支约定：`t08-01-bootloader`（基于 `origin/master` `eed6c0b`；课程原文要求分支名为 `initial_bootloader_Arch_ope`，按个人仓库统一命名习惯使用 `t08-01-bootloader`）  
> 当前状态：**预备材料已就绪，待 CubeMX 建工程、盲写核心跳转代码并上板实测**（未烧录验证前不标记完成）

## 目录结构

| 路径 | 用途 |
| :--- | :--- |
| `Bootloader/` | Bootloader 独立 Keil 工程目录（含 20% 核心跳转盲写骨架 `bootloader_jump_skeleton.c`） |
| `APP/` | APP 独立 Keil 工程目录（配置偏移地址与 `SCB->VTOR`） |
| `docs/t08-01-学习工作台.html` | 单文件浅色交互学习网页（Flash 分区图、MSP 掩码校验器、跳转逐步模拟器、自测与面试问答） |
| `docs/t08-01-思维导图.md` | Mermaid 思维导图 + 知识结构树（含 8-2 OTA 衔接） |
| `docs/t08-01-Bootloader学习笔记与开工清单.md` | 今晚实操步骤、真实扇区避坑说明、3 道深水面试问答与 10 分钟压缩包 |
| `t08-01-Bootloader流程图.drawio` | 可二次编辑 Draw.io 双页图（第 1 页：启动与跳转流程；第 2 页：F411 Flash 分区与扇区对齐 + RTT 共享 RAM） |

## Flash 与 SRAM 分区对照

> **工程重要提示**：STM32F411CEUx 内部 Flash 的扇区 4 是 `0x08010000 ~ 0x0801FFFF`（64 KB）。教程采用的 `0x08019000` 位于扇区 4 中间——**仅用 J-Link 分开下载且 BL < 64 KB 时能跑通**；如果后续做 8-2 OTA 扇区擦写，务必将 APP 起始地址对齐到扇区边界（如 `0x08008000` / `0x08010000` / `0x08020000`）。

| 方案 | 区域 | 起始地址 (`IROM1`) | 大小 (`Size`) | 覆盖扇区 | 备注 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 教程对照 | Bootloader | `0x08000000` | `0x19000` (100 KB) | S0~S3 + S4 前 36 KB | 与思源第 18 篇及课程截图一致 |
| 教程对照 | APP | `0x08019000` | `0x67000` (412 KB) | S4 后 28 KB + S5~S7 | **非扇区边界**，仅推荐 8-1 验证 |
| 扇区对齐（推荐） | Bootloader | `0x08000000` | `0x08000` (32 KB) | S0~S1（16 KB × 2） | 课程 Q&A 也建议 BL 预留 32 KB |
| 扇区对齐（推荐） | APP | `0x08008000` | `0x78000` (480 KB) | S2~S7 | 擦除 APP 绝对不会误伤 BL |
| 芯片共用 | SRAM | `0x20000000` | `0x20000` (128 KB) | — | 栈顶 `MSP` 必须落在此区间 |

> 两种方案只要 **BL 中的 `APP_FLASH_ADDR`**、**APP 的 Keil `IROM1 Start`** 和 **APP 的 `SCB->VTOR` 偏移** 三处完全一致，就都能正常跳转。

## 实测状态（待回填）

- [ ] BL 工程编译 `0 Error, 0 Warning`（已勾 `Use MicroLIB`）
- [ ] APP 工程编译 `0 Error, 0 Warning`（已勾 `Use MicroLIB`）
- [ ] 串口（115200 8N1）实测先输出 `bootloader running...` 后稳定输出 `helloworld`
- [ ] 异常用例 1：只下载 APP 到偏移地址（不烧 BL）确认无法自行启动
- [ ] 异常用例 2：注释 `SCB->VTOR` 后验证中断异常 / 恢复后正常
- [ ] 异常用例 3（加分）：BL 跳转前关 `SysTick` + `__set_CONTROL(0)`，测试跳入带 FreeRTOS 的 APP
- [ ] 补拍串口截图 & 填入思源第 18 篇，完成 Git 提交推送
