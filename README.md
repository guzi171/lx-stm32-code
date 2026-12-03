# 代码实现

ADC1 + DMA 双缓冲区交替采集

- V1：malloc 申请 buffer1/buffer2 并初始化
- V2：启动 ADC DMA 采集并实现完成/错误回调
- V3：创建队列 xQueue1 完成收发单测
- V4：DMA 完成中断向 xQueue1 发送通知唤醒任务
- V5：通过 dma_block 切换双缓冲区交替采集
- V6：拆分为控制与输出双任务，双队列协同换算电压并交替打印
