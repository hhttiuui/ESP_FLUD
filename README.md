# ESP32-C3 流体灯

工程从 [MSPM0G3507 固件](https://github.com/hhttiuui/MSPM0G3507_FLUID) 移植，使用 ESP-IDF 6.1.1。保留 FLIP/PIC 流体、静态图、文字滚动、图片和动图、几何场景，以及按键切换、亮度、图片朝向、低电保护和串口协议。C3 使用软件 Q24 运算，按键由独立的 5 ms FreeRTOS 任务扫描。

## 配置与接线

在 VS Code 打开工程，运行 **ESP-IDF: SDK Configuration Editor**，进入 **Fluid panel hardware**，按实际接线分别启用 SPI、三个按键和电池 ADC。默认关闭这三组外设，USB 串口和软件流体仍可运行。

| 信号 | 默认 GPIO | 用途 |
| --- | --- | --- |
| SCLK、MOSI | 6、7 | 点阵与 IMU 共用 SPI2 |
| MISO | 5 | IMU SDO |
| CS_LED、CS_IMU | 10、4 | HT16D33A 与 LSM6DS3TR-C 的独立片选 |
| USER1、USER2、USER3 | 1、3、20 | 内部上拉，按下时接地 |
| BAT_ADC | 0 | ADC1，连接电池分压中点 |
| Power hold、Status LED | 默认关闭 | 按实际 PCB 设置 GPIO |

GPIO18/19 留给原生 USB。已有 G3507 板如果继续作为外设板使用，要先隔离 G3507 的总线输出，并核对电平与电源。电池分压默认沿用 G3507 的 10 kΩ/10 kΩ，ADC1 以校准后的毫伏值乘 2 换算电池电压。启用 ADC 后，低电确认会执行原有的低电动作。电源保持脚按原版高电平维持供电，确认锁存线路后再配置。

## 编译、连接和验证

1. 在 VS Code 选择 esp32c3 和开发板 COM 口，烧录方式选 **UART**，用 **ESP-IDF: Build Your Project** 和 **ESP-IDF: Flash Your Project**。
2. 用 Chrome 或 Edge 打开 pc/studio.html，选择同一个串口。原生 USB 运行原 G3507 二进制和文本协议。连接 Studio 前先退出其他串口监视器。
3. 依次验证流体、按键导航、亮度、图片上传、动画上传后重启恢复、电池电压以及关机。需要 VOFA 遥测时发送 div 1 启用，发送 div 0 关闭。
4. 默认将原生 USB 留给 Studio 和 VOFA，应用系统控制台已关闭，避免日志混入二进制串口流。

fluid_assets 是独立的 Flash 数据分区。图片和动画保留两个槽及原传输格式，按 ESP 的 4 KiB 扇区重新分区。G3507 芯片里的资源需要用上位机重新上传。
