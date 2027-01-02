# t10-01-led_bridge

第十阶段第一节（10-1）：基于 LED 控制实践桥接模式（Bridge Pattern）四层解耦架构（`APP → Handler → Driver → System Adaption/HAL`）。

- `led_bridge/BSP/led/`：实现 `bsp_led_driver`（硬件操作/时基/OS 延时抽象）与 `bsp_led_handler`（多实例注册、临界区保护、队列异步事件消费）。
- `led_bridge/System/`：通过 `system_adaption` 注入 FreeRTOS 队列/线程/临界区与 WeAct STM32F411 `PC13` GPIO 实现，并将实例聚合到自定义 `.sct` 的 `bsp_target (0x20019000)` 段。
- `docs/`：含桥接架构全景图、COM3 真机运行实证图、NoteBoard 双图（`.drawio` + `.mindmap`）及 `bridge_practice.c` 骨架练习。
