# STM32F4 / FreeRTOS 多传感器监测终端

包含可接入 STM32CubeIDE 工程的 HAL / FreeRTOS 采集任务及独立 OTA 暂存库。

| 目录 | 职责 |
| --- | --- |
| firmware/ | HAL I²C 访问 MPU6050，FreeRTOS 周期采集，用深度为 1 的队列将最新样本送到显示任务 |
| include/ota.h、src/ota.c | 存储回调、版本检查、顺序分包、重复包读取比对、按块读回 CRC32 |
| firmware/w25q64_ota.c | HAL SPI 后端，检查 JEDEC ID，按扇区擦除，按页写入并等待芯片就绪 |
| src/main.c | 内存存储后端与异常场景验证 |

## 接入 STM32F4

1. 在 STM32CubeIDE 工程中启用 HAL I²C 和原生 FreeRTOS。开启动态分配，配置两级应用优先级及 INCLUDE_vTaskDelete、INCLUDE_vTaskDelay、INCLUDE_vTaskDelayUntil。
2. 加入 firmware/monitor_app.c 和头文件。CubeMX 初始化 I²C 后、启动调度器前，构造 MonitorConfig 并调用 monitor_start。地址填 MPU6050 的 7 位地址 0x68 或 0x69。
3. on_sample 回调在显示任务上下文执行，收到的是 MPU6050 原始有符号样本。回调应及时返回，sample 指针仅在本次调用有效。可在回调里接入自己的显示适配器。若共用 I²C 总线，由板级集成提供互斥。
4. 加入 firmware/w25q64_ota.c、src/ota.c 及头文件。SPI 配置为主机、8 位、MSB first、模式 0 或模式 3，使用 GPIO 作为软件片选。填写 W25q64Partition，基址和长度均按 4 KiB 对齐，专用暂存区不得与日志或其他分区重叠。调用 w25q64_ota_storage 绑定后端，首次调用前将 OtaSession 清零。与同一 SPI 总线上的设备共享时，由板级代码在事务外串行化访问。

OTA 顺序是 ota_begin → ota_stage → ota_finish。CRC32 校验直接读回暂存区。成功后 ota.ready 仅表明镜像完整；实际安装、断电恢复、签名认证和 Bootloader 跳转由设备工程实现。仓库提供任务与 OTA 接口，BLE 服务、LVGL 页面和板级引脚由使用者接入。

## 在电脑上验证 OTA

    cmake -S . -B build
    cmake --build build
    ctest --test-dir build -C Debug --output-on-failure

测试覆盖越界、乱序、冲突重传、旧版本、读回损坏、CRC32 及异常后重试。Windows 上使用 MinGW Makefiles 时，建议在纯 ASCII 路径构建。

芯片指令参考 [Winbond W25Q64JV 数据手册入口](https://www.winbond.com/hq/product/code-storage-flash/qspi-nor/w25q-jv/?__locale=en&partNo=W25Q64JVSSIQ)。
