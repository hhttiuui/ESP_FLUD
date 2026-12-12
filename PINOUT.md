# ESP32-C3 流体灯引脚与功能

本表对应原工程 ESP32-C3 板的 **U3 · ESP32-C3-MINI-1-N4**。引脚分配以原理图网表为准，固件配置见 [sdkconfig.defaults](sdkconfig.defaults) 和 [Fluid panel hardware](main/Kconfig.projbuild)。焊盘编号可对照 [乐鑫模组引脚表](https://documentation.espressif.com/esp32-c3-mini-1_datasheet_en.pdf#page=11)。

## 主控焊盘和信号

| 模组焊盘 | GPIO 或引脚 | 原理图网络 | 接线和用途 |
|---:|---|---|---|
| 1、2、11、14、36–53 | GND | `GND` | 接地，包含底部接地焊盘 |
| 3 | 3V3 | `3V3` | SY8088AAC 的 3.3 V 输出 |
| 8 | EN | `EN` | R4（10 kΩ）上拉到 3.3 V，C3（1 µF）接地 |
| 12 | GPIO0 | `BAT_SENSE` | ADC1_CH0，电池分压采样 |
| 13 | GPIO1 | `CHG_SENSE` | ADC1_CH1，TP4056 状态分压，固件待读取 |
| 5 | GPIO2 | 启动绑带，未贴标签 | R1（10 kΩ）上拉到 3.3 V |
| 6 | GPIO3 | `PWR_HOLD` | 经 R22（3 kΩ）驱动 U9 栅极。高电平维持供电 |
| 18 | GPIO4 | `USER3` | SW1 功能键。R6（10 kΩ）上拉，按下接地 |
| 19 | GPIO5 | `SPI_MISO` | U7 LSM6DS3TR-C 第 1 脚 SDO/SA0 |
| 20 | GPIO6 | `SPI_SCLK` | U2 第 8 脚 CLK、U7 第 13 脚 SPC |
| 21 | GPIO7 | `SPI_MOSI` | U2 第 9 脚 DIO、U7 第 14 脚 SDI |
| 22 | GPIO8 | 启动绑带，未贴标签 | R3（10 kΩ）上拉到 3.3 V。下载时保持为高 |
| 23 | GPIO9 | 启动绑带，未贴标签 | R2（10 kΩ）上拉到 3.3 V。复位时拉低可进入下载模式 |
| 16 | GPIO10 | `LED_CS` | U2 HT16D33A 第 7 脚 CSB，R9（10 kΩ）上拉 |
| 26 | GPIO18 | `USB_DM` | 原生 USB D− |
| 27 | GPIO19 | `USB_DP` | 原生 USB D+ |
| 30 | GPIO20 / RXD0 | `USER1` | U8 一键开关机，R5（10 kΩ）上拉，按下经 D5 拉低 |
| 31 | GPIO21 / TXD0 | `IMU_CS` | U7 第 12 脚 CS，R8（10 kΩ）上拉 |
| 4、7、9、10、15、17、24、25、28、29、32–35 | NC | — | 模组保留焊盘，悬空 |

当前原理图无独立 BOOT 或 RESET 按键。Wi-Fi 和 BLE 使用模组内置无线功能。 [乐鑫下载说明](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/download-guidelines.html)

## 按键与电源

| 按键 | 电路 | 功能 |
| --- | --- | --- |
| USER1（U8） | GPIO20，按下为低 | 关机时开机。开机后短按松手切换场景类别，长按约 2 秒关机 |
| USER3（SW1） | GPIO4，按下为低 | 短按松手切换当前类别内的下一项，长按约 0.8 秒切换亮度档位 |
| USER2 | 未安装，固件配置为 `-1` | 无实体按键 |

USER1 按下后，D4 拉低高边 PMOS Q3 的栅极，接通 `SYS_SW`。ESP32-C3 启动后拉高 GPIO3，U9 接替按键保持供电。关机时固件将 GPIO3 拉低，释放自锁。功能键 GPIO4 由固件去抖。

- **电池电压**。H7 的 1 脚是 `BAT`，2 脚是 `GND`。自锁后的 `SYS_SW` 通过 R20、R21 的 10 kΩ / 10 kΩ 分压送到 GPIO0。若 `SYS_SW` 为 4.2 V，采样点约 2.1 V。固件按校准值乘 2 换算，关机后分压停止供电。
- **充电状态**。USB 的 `VBUS` 给 TP4056 供电。R14（3 kΩ）连接 PROG。CHRG、STDBY 分别经 R26（10 kΩ）、R27（20 kΩ）汇到 GPIO1 的 `CHG_SENSE`。这个节点还有 R7（10 kΩ）上拉、R28（20 kΩ）下拉和 C20（100 nF）滤波。当前固件只采样电池电压，充电状态读取及屏幕显示待实现。

## USB、SPI 与灯板

- **USB-C（J1）**。A6、B6 并为 D+，A7、B7 并为 D−。两路均接 U4 ESD 保护，分别经过 R12、R13 的 22 Ω 串阻接 GPIO19、GPIO18。CC1、CC2 各用 5.1 kΩ 下拉。原生 USB Serial/JTAG 提供烧录和应用通信。 [乐鑫 USB Serial/JTAG 指南](https://docs.espressif.com/projects/esp-iot-solution/en/release-v2.0/usb/usb_overview/usb_serial_jtag.html)
- **SPI2**。HT16D33A 与 LSM6DS3TR-C 共用时钟和 MOSI，各用独立片选。MISO 只接 IMU。固件以轮询方式读取 IMU。当前原理图的 INT1、INT2 接地，启用中断输出前需修改接线。 [ST 引脚定义](https://www.st.com/resource/en/application_note/dm00472670-lsm6ds3tr-c-always-on-3d-accelerometer-and-3d-gyroscope-stmicroelectronics.pdf#page=3)
- **灯板**。当前原理图将 HT16D33A 的 VDD 和两路 LED_VDD 接到 3.3 V，VSS/LEDVSS 接地。显示映射沿用 15 × 16 逻辑点阵。 [原板面板映射](main/led_matrix.c)

| 灯板连接器 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| J2 | CA1 | CA3 | CA5 | CA7 | CA10 | CA13 | CA15 | CA17 |
| J3 | CA2 | CA4 | CA6 | CA8 | CA12 | CA14 | CA16 | CA18 |

## 固件配置

当前工程默认启用 GPIO20 / GPIO4 两键、GPIO0 电池 ADC、GPIO3 电源保持和外部 SPI2。SPI2 使用 GPIO6 / GPIO7 / GPIO5，灯板和 IMU 片选分别是 GPIO10 / GPIO21。固件在应用启动时先把两个片选置高。Flash 容量按 N4 模组设为 4 MB。原生 USB 用于烧录及 Studio、VOFA 通信。模组天线留空要求见 [乐鑫布局指南](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/pcb-layout-design.html)。

## 投板前核对

- **灯驱动供电**。U2 的逻辑 VDD 和两个 LED_VDD 焊盘目前均接 3.3 V。3.3 V 在逻辑 VDD 的范围内，LED_VDD 的规格为 4.5–5.5 V。建议将两个 LED_VDD 与逻辑电源分开，并按电池供电方案提供符合规格的电压。 [Holtek 应用指南](https://www.holtek.com/webapi/116745/an0568en.pdf#page=1)
- **IMU 片选**。GPIO21 同时是 UART0 TX，ROM 启动日志可能在应用接管前拉低片选。应用启动后会将片选拉高，R8 负责未驱动阶段的上拉。首次上电时建议同时观察 IMU_CS 和 SCLK 并确认 IMU 可读。 [ESP32-C3 技术参考手册](https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf#page=200)
- **下载恢复**。建议预留 GPIO9、EN 和 GND 测试点，便于在复位时拉低 GPIO9 进入下载模式。 [乐鑫下载说明](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/download-guidelines.html)
