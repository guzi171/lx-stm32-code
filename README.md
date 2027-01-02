# t10-02-aht21

第十阶段 10-2～10-7：AHT21 温湿度传感器四层桥接驱动开发（模拟 IIC + `driver.h/.c` + `handler.h/.c` + SWUT 单元测试）。

- `aht21_demo/BSP/aht21/`：实现 `bsp_aht21_driver`（6 项防御校验、`0x18` 校准位、`0x80` 忙等、7 字节 CRC-8 校验、防负温下溢 20-bit 解算）与 `bsp_aht21_handler`（数据新鲜度缓存 + 异步事件回调）。
- `aht21_demo/System/`：通过 `aht21_adaption` 适配 `Core/IIC` 模拟 IIC（PB13/PB14）、DWT 延时与 FreeRTOS 队列/任务。
- `tests/swut_aht21/`：宿主机 Mock 单元测试（12 项用例，`gcc -std=c99 -Wall -Wextra -Werror -Wpedantic` 全通过）；`docs/` 含 `.excalidraw` 手绘白板、`.drawio` 架构图、`.mindmap` 思维导图及单测实证图；无实物模块，实机 I2C 波形待接实物复测。
