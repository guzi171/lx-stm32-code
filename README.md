# t08-01-bootloader（第八阶段 8-1：Bootloader 初探与实现）

> 硬件平台：WeAct STM32F411CEUx（512 KB Flash / 128 KB SRAM）  
> 分支约定：`t08-01-bootloader`（基于 `origin/master` `eed6c0b`）  
> 当前状态：**已按物理扇区整边界重构为 128 KB / 384 KB 分区，完成双工程静默编译与 WeAct F411 真机上板实测**

## 目录结构

| 路径 | 用途 |
| :--- | :--- |
| `Bootloader/` | Bootloader 独立 Keil 工程（`0x08000000` / 128 KB）及盲写练习骨架 `bootloader_jump_skeleton.c` |
| `APP/` | APP 独立 Keil 工程（`0x08020000` / 384 KB，配置 `SCB->VTOR` 重定位） |
| `docs/t08-01-bootloader-diagram.png` | 128KB/384KB 整扇区对齐分区、5 步跳转流程、向量表解释与真机回读总览图 |
| `docs/t08-01-学习工作台.html` | 单文件浅色交互学习网页 |
| `docs/t08-01-思维导图.md` | Mermaid 思维导图 + 知识结构树 |
| `docs/t08-01-Bootloader学习笔记与开工清单.md` | 原理说明、扇区避坑与面试问答 |
| `t08-01-Bootloader流程图.drawio` | 可二次编辑 Draw.io 流程图 |

## Flash 与 SRAM 分区（整扇区对齐，推荐标准方案）

STM32F411CEUx 内部 Flash 共 512 KB（Sector 0~3 各 16 KB + Sector 4 为 64 KB + Sector 5~7 各 128 KB）。  
本项目采用**严格扇区对齐**的整数分区，擦除 APP 时绝不会误伤 Bootloader：

| 区域 | 起始地址 (`IROM1` / `IRAM1`) | 大小 (`Size`) | 覆盖扇区 | 说明 |
| :--- | :--- | :--- | :--- | :--- |
| Bootloader (BL) | `0x08000000` | `0x20000` (128 KB) | S0 ~ S4（16KB×4 + 64KB） | 上电固定入口，负责校验并跳转 APP |
| APP (主程序) | `0x08020000` | `0x60000` (384 KB) | S5 ~ S7（128KB×3） | `0x20000 + 0x60000 = 0x80000` (512 KB) |
| SRAM | `0x20000000` | `0x20000` (128 KB) | — | 栈区间 `0x20000000 ~ 0x2001FFFF`（满递减栈顶允许 `0x20020000`） |

> 只要 **BL 的 `APP_FLASH_ADDR`**、**APP 的 Keil `IROM1 Start`** 和 **APP 的 `SCB->VTOR`** 三处严格一致（均为 `0x08020000`），即可稳定跳转。

## 真机实测记录（2026-12-26）

- **静默编译（`UV4.exe -r`）**：
  - `Bootloader/bl_app`：`0 Error(s), 0 Warning(s)`（`bootloader.hex` 起始 `0x08000000`）
  - `APP/app`：`0 Error(s), 0 Warning(s)`（`app.hex` 起始 `0x08020000`）
- **J-Link 烧录与寄存器回读**：
  - `0x08000000` 向量表：`MSP = 0x20000460`，`Reset_Handler = 0x080001B1`
  - `0x08020000` 向量表：`MSP = 0x20000460`，`Reset_Handler = 0x080201B1`
  - 运行态：`SCB->VTOR (0xE000ED08) = 0x08020000`，`PC = 0x080202D8`，`LR = 0x080202DD`，`MSP = 0x20000450`，`CONTROL = 0x00`，`PRIMASK = 0x00`
- **COM3 串口输出（115200 8N1）**：
  ```text
  ========================================
  [BL] Bootloader running @ 0x08000000
  [BL] APP_ADDR     = 0x08020000
  [BL] APP MSP      = 0x20000460
  [BL] ResetHandler = 0x080201B1
  [BL] Valid APP found! Jumping to APP...
  [APP] APP started! VTOR = 0x08020000
  [APP] helloworld! VTOR=0x08020000, tick=3
  [APP] helloworld! VTOR=0x08020000, tick=509
  [APP] helloworld! VTOR=0x08020000, tick=1014
  [APP] helloworld! VTOR=0x08020000, tick=1519
  [APP] helloworld! VTOR=0x08020000, tick=2024
  ```
