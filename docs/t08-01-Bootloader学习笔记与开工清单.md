# t08-01 Bootloader 学习笔记与今晚开工清单

> 目标：今晚完成 **8-1 Bootloader → APP 实机跳转** 最小闭环（编译 + J-Link 烧录 + 串口实测 + 异常对照 + Git 推送），并完成 3 道面试深水追问。

---

## 一、今晚 90–120 分钟执行时间线（建议按表推进）

| 阶段 | 建议耗时 | 动作 | 过关标准 |
| :--- | :---: | :--- | :--- |
| **1. 互动理解** | 15 分钟 | 打开 `docs/t08-01-学习工作台.html`，点一遍 Flash 分区、MSP 掩码计算、跳转动画与 3 道自测 | 能脱稿说出为什么查 `0x2FFE0000` 和为什么必须写 `SCB->VTOR` |
| **2. 盲写骨架** | 10 分钟 | 补全 `Bootloader/bootloader_jump_skeleton.c` 的 `TODO 1~5` 交给 AI Review | 5 处全对且说出 `DisablePeripherals()` 调用顺序 |
| **3. 建双工程** | 25 分钟 | 在 `Bootloader/` 与 `APP/` 配好 CubeMX + Keil（`Use MicroLIB`、`IROM1`、J-Link **Erase Sectors**） | 两边都能 `0 Error, 0 Warning` |
| **4. 烧录实测** | 20 分钟 | 先烧 BL、再烧 APP；打开串口助手（115200 8N1）看输出 + 跑 2 个对照实验（只烧 APP、注释 `VTOR`） | 串口稳定先出 BL 日志再出 APP `helloworld`，拍 1–2 张截图 |
| **5. 面试抽查 & 提交** | 20 分钟 | 让 AI 连环追问 3 问；提交推送 `t08-01-bootloader`；把截图补进思源第 18 篇 | Git 远端对齐 + 思源第 18 篇补图 |

---

## 二、4 个最容易踩的真机坑（提前排雷）

1. **下载 APP 把 Bootloader 擦没了**：Keil `Flash Download` 里检查必须勾 **Erase Sectors**，绝不能勾 **Erase Full Chip**。
2. **先调 `DisablePeripherals()` 导致 BL 日志丢失**：`HAL_UART_DeInit(&huart1)` 会直接关闭串口外设；正确顺序是 **先 `printf` → 等发送完成（`HAL_Delay(5)` 或查 `UART_FLAG_TC`）→ 再关外设/关中断 → `__set_MSP` → 跳转**。（课程原文 `03_Bootloader.md` 自己 Q&A 也勘误了这一点。）
3. **忘记勾选 `Use MicroLIB`**：`printf` 重定向会静默卡死在半主机模式，串口一个字节都不出。
4. **APP 卡死在 `HAL_Delay()` 或进入 `HardFault`**：
   - 检查 APP 开头是否写了 `SCB->VTOR = FLASH_BASE | <偏移量>;` 和 `__enable_irq();`；
   - 如果 BL 里开了 `SysTick` / `TIM` / FreeRTOS，跳转前务必把 `SysTick->CTRL = LOAD = VAL = 0;` 并执行 `__set_CONTROL(0);`。

---

## 三、教程地址 `0x08019000` vs F411 真实扇区边界

STM32F411CEUx（512 KB Flash）实际扇区分布：

- **Sector 0**：`0x08000000 ~ 0x08003FFF`（16 KB）
- **Sector 1**：`0x08004000 ~ 0x08007FFF`（16 KB）
- **Sector 2**：`0x08008000 ~ 0x0800BFFF`（16 KB）
- **Sector 3**：`0x0800C000 ~ 0x0800FFFF`（16 KB）
- **Sector 4**：`0x08010000 ~ 0x0801FFFF`（64 KB）
- **Sector 5**：`0x08020000 ~ 0x0803FFFF`（128 KB）
- **Sector 6**：`0x08040000 ~ 0x0805FFFF`（128 KB）
- **Sector 7**：`0x08060000 ~ 0x0807FFFF`（128 KB）

**关键结论（面试加分点）**：
- 教程将 APP 放在 `0x08019000`，其实**切在 Sector 4 中间**。8-1 用 J-Link 下载且 BL 仅占 10 KB 左右（在 Sector 0 内）时不会冲突；
- 但到 **8-2 OTA 升级**需要擦除 APP 扇区时，按扇区擦除会抹掉整个 Sector 4（`0x08010000 ~ 0x0801FFFF`）。因此工程实战中，BL 与 APP 的边界必须对齐扇区（如 `0x08008000` 留 32 KB BL，或 `0x08020000` 留 128 KB BL）。

---

## 四、10 分钟面试压缩包（初稿 · 实测后补上你亲踩的坑）

### 核心机制（一句话版）
上电后硬件固定从 `0x08000000` 读取初始 `MSP` 与 `Reset_Handler` 执行 Bootloader；BL 校验 APP 栈顶落在 128 KB SRAM（`((*(__IO uint32_t*)APP_ADDR) & 0x2FFE0000) == 0x20000000`）后，关外设/关 `SysTick`/关中断、切 `MSP`、跳 `APP_ADDR + 4`（`Reset_Handler`）；APP 入口重定位 `SCB->VTOR` 并开中断。

### 3 个深水面试追问
1. **为什么 `Reset_Handler` 地址要强转成 `pFunction` 跳转，而不是直接 `goto` 或写 `main()`？**
   - `main()` 前必须跑 APP 的启动代码（复制 `.data`、清零 `.bss`、初始化 FPU/C 库 `__main`），因此必须跳到 APP 向量表第 2 个字 `Reset_Handler`（最低位 bit0 为 `1`，代表 Thumb 状态，否则跳进 `UsageFault`）。
2. **`0x2FFE0000` 掩码如果换成 64 KB SRAM 的芯片（如 STM32F401/F103）该怎么改？**
   - 64 KB = `0x10000`（低 16 位偏移），掩码为 `0x2FFF0000`；128 KB = `0x20000`（低 17 位偏移），掩码为 `0x2FFE0000`；通用公式：`~((SRAM_SIZE - 1)) & 0x2FFFFFFF`（或直接用区间判断更直观不易出错：`msp >= 0x20000000 && msp <= 0x20020000`，注意 Cortex-M 满递减栈初始栈顶通常**正好等于** `0x20020000`，而 `0x20020000 & 0x2FFE0000` 反而会误判失败！——超硬核的边界点！）。
3. **如果 Bootloader 和 APP 都用 FreeRTOS + RTT，跳转有哪些坑？**
   - 关 `SysTick`、清 NVIC 使能/挂起标志（`ICER`/`ICPR`）、执行 `__set_CONTROL(0)` 从 `PSP` 切回 `MSP`；RTT 若想不丢日志不断线，需在 `.sct`/`.ld` 中划出同一块 `NOLOAD` 共享 RAM 放置 `_SEGGER_RTT` 控制块。

### 1 个真实坑点（实测后补充）
- `[待今晚实测后填入你真正遇到并解决的问题]`

---

## 五、关于 8-2（OTA 加密升级框架）的衔接

今晚建议先把 **8-1** 完整收口推送。**8-2** 的核心是在 8-1 的跳转地基上叠加三件事：
1. **双区/备份分区**：`BL`（标准库缩至 ~20 KB）+ `App Run` + `App Back`（按 F411 扇区 0~7 对齐）；
2. **传输协议**：Ymodem 分包接收 + CRC 校验；
3. **加解密与防变砖**：AES-256（16 字节分组 / IV 同长）解密写入 + Flash「解锁 → 擦除扇区 → 写入 → 校验 → 上锁」。
