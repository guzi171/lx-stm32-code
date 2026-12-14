# t07-01-usart

第七阶段第一小节：串口接收不定长数据并结合 DMA 实现环形缓冲区（基于 `t05-02-easylog_rtt` 起步）。

## 演进路线
- **V1**：单字节中断 + A-B Buffer 双缓冲 + 队列通知线程 A + RTT 打印
- **V2**：双 Buffer 升级为环形缓冲区（Ring Buffer）
- **V3**：线程 A 加入状态机（帧头 / 帧尾解析）
- **V4**：数据包末尾增加校验和 + 上位机模拟验证
- **V5**：串口空闲中断 + `HAL_UARTEx_ReceiveToIdle_DMA` + `DMA_CIRCULAR`（半满 / 全满 / 空闲三中断）
