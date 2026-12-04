# STM32F4 / FreeRTOS 多传感器监测终端 · 公开演示

展示便携监测终端的数据链路和 OTA 固件暂存流程。C11 主机演示用内存模拟外部 Flash，并以可复现的样例验证版本检查、CRC32 和分包重传。

## 项目架构

| 模块 | 简历项目中的技术 | 本仓库的可验证范围 |
| --- | --- | --- |
| 采集与调度 | FreeRTOS、MPU6050 / I²C、消息队列、信号量 | 给出任务与数据职责 |
| 交互与显示 | LVGL、SPI DMA 双缓冲、按键事件 | 给出缓冲所有权和完成事件的集成办法 |
| 存储与 OTA | W25Q64、BLE 分包、Bootloader、CRC 校验 | 模拟分包写入、重传确认、版本检查、完整性验证 |

采集任务将传感器样本交给队列，GUI 任务消费样本并独占 LVGL 调用。SPI DMA 传输期间由驱动持有正在发送的缓冲区，完成回调通知 GUI 回收。OTA 接收任务串行写入暂存区，完整校验后才允许产生升级就绪状态。实际 Bootloader 还需要持久化升级标志和电源中断恢复设计，CRC32 适用于完整性检查，固件来源验证需另外实现。

## 构建和运行

需要 C11 编译器和 CMake 3.16+。

    cmake -S . -B build
    cmake --build build
    ctest --test-dir build -C Debug --output-on-failure

验证 CRC32 标准测试向量、旧版本拒收、越界和乱序拒收、相同分包重传、错误 CRC 拒绝及成功验证。测试入口位于 src/main.c。

这是根据简历描述重新实现的主机端演示，板级固件和真实 BLE、显示、Flash 设备接入属于实机工程。

Windows 使用 MinGW Makefiles 生成器时，建议将仓库放在仅含 ASCII 字符的路径下。
