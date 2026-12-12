# ESP32-C3 流体灯

工程从 [MSPM0G3507 固件](https://github.com/hhttiuui/MSPM0G3507_FLUID) 移植，使用 ESP-IDF 6.1.1。保留 FLIP/PIC 流体、静态图、文字滚动、图片和动图、几何场景，以及按键切换、亮度、图片朝向、低电保护和串口协议。C3 使用软件 Q24 运算，按键由独立的 5 ms FreeRTOS 任务扫描。

## 配置与接线

下表对应当前 ESP32-C3-MINI-1-N4 主板。模组焊盘、启动脚、USB-C 和电源接线见 [PINOUT.md](PINOUT.md)。

| GPIO | 原理图网络 | 用途 |
| --- | --- | --- |
| 0 | `BAT_SENSE` | 电池电压 ADC，读取 10 kΩ / 10 kΩ 分压中点 |
| 1 | `CHG_SENSE` | TP4056 充电状态 ADC，当前固件尚未读取 |
| 3 | `PWR_HOLD` | 高电平维持电源自锁 |
| 4 | `USER3` | 功能键，松开为高，按下为低 |
| 5 | `SPI_MISO` | IMU 数据输出 |
| 6、7 | `SPI_SCLK`、`SPI_MOSI` | 点阵与 IMU 共用 SPI2 时钟及数据输入 |
| 10、21 | `LED_CS`、`IMU_CS` | HT16D33A、LSM6DS3TR-C 各自的低有效片选 |
| 18、19 | `USB_DM`、`USB_DP` | 原生 USB 烧录、Studio 和 VOFA 通信 |
| 20 | `USER1` | 一键开关机及场景类别切换 |

主板有两个实体按键。**USER1** 在关机时按下开机，运行时短按松手切换场景类别，长按约 2 秒关机。**USER3** 短按松手切换当前类别内的下一项，长按约 0.8 秒切换亮度档位。原 USER2 未装，固件配置为 `-1`。

[sdkconfig.defaults](sdkconfig.defaults) 已启用这两个按键和 GPIO0 电池 ADC，并将 GPIO3 设为电源保持输出。电池电压按校准后的采样值乘 2 换算，用于低电保护。外部 SPI2 默认启用，点阵片选为 GPIO10，IMU 片选为 GPIO21。Flash 按 N4 模组设为 4 MB。启停外设可在 **ESP-IDF: SDK Configuration Editor → Fluid panel hardware** 调整。

## 编译、连接和验证

1. 用数据线连接主板 USB-C。在 VS Code 选择 ESP32-C3 和原生 USB Serial/JTAG 枚举出来的 COM 口，然后执行 **ESP-IDF: Build Your Project** 和 **ESP-IDF: Flash Your Project**。也可以用 `idf.py -p COMx flash`。
2. 用 Chrome 或 Edge 打开 pc/studio.html，选择同一个串口。原生 USB 运行原 G3507 二进制和文本协议。连接 Studio 前先退出其他串口监视器。
3. 依次验证流体、按键导航、亮度、图片上传、动画上传后重启恢复、电池电压以及关机。需要 VOFA 遥测时发送 div 1 启用，发送 div 0 关闭。
4. 默认将原生 USB 留给 Studio 和 VOFA，应用系统控制台已关闭，避免日志混入二进制串口流。

fluid_assets 是独立的 Flash 数据分区。图片和动画保留两个槽及原传输格式，按 ESP 的 4 KiB 扇区重新分区。G3507 芯片里的资源需要用上位机重新上传。

## 无线连接上位机

USB 串口、Wi-Fi 和 BLE 都使用原来的命令格式。静态画面用原有的 `0xA5` 直显包，图片和动图写槽用原有的 BEGIN、DATA、END 包及 CRC16。图片由同一个 Studio 页面转成 15 × 16 点阵，固件的三条连接进入同一个命令解析器。无线入口也接受原有的换行结尾文本命令，例如 `bc 128`。VOFA FireWater 遥测仍从 USB 串口输出。

无线两项默认关闭。通过 **ESP-IDF: SDK Configuration Editor** 启用：

- **Wi-Fi**。在 **Wireless Studio connection** 勾选 **Wi-Fi hotspot for Studio**，设置 8–63 字节的 WPA2 热点密码。烧录后手机连接热点 `ESP-FLUID`，打开 [192.168.4.1](http://192.168.4.1)，选择 **Wi-Fi → 连接**。同一页面可以导入图片、发送当前帧和写入动图槽。
- **BLE**。在 **Component config → Bluetooth** 启用蓝牙、选择 **NimBLE** Host 并启用 NimBLE Security Manager。回到 **Wireless Studio connection** 勾选 **Bluetooth LE Studio connection**。在支持 Web Bluetooth 的浏览器通过 HTTPS 或 localhost 打开 `pc/studio.html`，选择 **蓝牙 LE → 连接**。BLE 使用加密的 Just Works 配对。iPhone 可以通过 Wi-Fi 热点打开 Studio。

电脑上测试 BLE 网页时，从项目根目录执行下面的命令，再用兼容浏览器打开 [127.0.0.1:8000/studio.html](http://127.0.0.1:8000/studio.html)。

```powershell
py -m http.server 8000 --bind 127.0.0.1 --directory pc
```

两项同时启用时，可在 **Component config → Wireless Coexistence** 检查软件共存配置。每条连接都可以发送普通命令。一次写槽的 BEGIN 到 END 应从同一条连接发送，若连接中断，约 10 秒后其他通道可以重新开始。

| 无线传输 | 发送和确认 |
| --- | --- |
| Wi-Fi | `POST /api/packet`，`Content-Type: application/octet-stream`，请求体是一条完整的原始命令。返回请求 ID，通过 `GET /api/packet?id=<id>` 查询状态。 |
| BLE 服务 UUID | `fa577820-5b14-4971-92be-0d2027a30001` |
| BLE 特征 UUID | `fa577820-5b14-4971-92be-0d2027a30002` |
| BLE 带响应写入 | `01` 开始，`02` 加 1–19 字节分包，`03` 提交。重组后的字节必须是一条完整的原始命令。 |
| BLE 读取 / Wi-Fi 状态 | `0` 无记录、`1` 待处理、`2` 已接收、`3` 解析或写入失败。 |

实板联调时，可先分别通过 USB 和无线发送同一张图，再上传一段动图，重启后从对应槽读取。接收文本命令的试验可用发送亮度命令的方式观察屏幕效果。
