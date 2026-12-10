# ESP32-C3 流体灯移植

首版保留 G3507 的 FLIP/PIC 定点求解器、170 粒子、15×16 面板映射和默认灰度曲线。C3 用软件 Q24 运算，ESP-IDF 的主任务按帧推进模拟，并从原生 USB 输出帧数、FPS、物理步耗时和亮点数。

## 编译和初次验证

在 VS Code 打开本目录，运行 **ESP-IDF: Build Your Project**。连接 C3 后选择它的 COM 口和 UART 烧录方式，再运行 **ESP-IDF: Build, Flash and Start a Monitor on Your Device**。默认关闭外部 SPI，`gravity=demo` 表示每两秒切换模拟重力方向。不接点阵和 IMU 也能验证求解器持续运行。

## 接线和启用

确认模组和原理图后，在 **ESP-IDF: SDK Configuration Editor → Fluid panel hardware** 启用外部 SPI 并设置引脚。下表是配置项的初始值，按实际接线修改。

| 信号 | 默认 C3 GPIO | 接线 |
| --- | --- | --- |
| SCLK | 6 | 点阵 CLK 与 IMU SPC 共用 |
| MOSI | 7 | 点阵 DIO 与 IMU SDI 共用 |
| MISO | 5 | IMU SDO |
| CS_LED | 10 | HT16D33A CSB |
| CS_IMU | 4 | LSM6DS3TR-C CS |

GPIO18/19 用于原生 USB。SPI2 的两个设备各有独立片选，点阵传输满足 CSB 的保持时间。芯片识别值为 `0x6A`，确认 IMU 的屏幕方向与 G3507 相同后再验证倾斜行为。点阵初始全局亮度为 64。原板若仍连接在这些信号上，先隔离 G3507 的输出，再让 C3 驱动总线，并确认电平与电源符合各器件要求。

本版覆盖流体、点阵输出、IMU 重力和 USB 日志。按键、电池 ADC、电源锁存、上位机协议、图片和动画存储、手机连接仍待移植。ESP32-C3 实板帧率以 USB 日志测量为准。
