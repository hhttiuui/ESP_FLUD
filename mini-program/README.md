# 流体灯工作台

这是 ESP32-C3 流体灯的微信小程序。界面沿用网页版 Studio 的四类素材，支持离线编辑、15 × 16 红灯白底预览、旋转预览、PNG 导出和复制当前帧的十六进制数据。预览方向仅用于检查效果。要把导入照片的转向写进素材，使用「图片旋转」。

## 手机运行

1. 用微信开发者工具导入本 `mini-program` 目录，填写自己已注册的小程序 AppID，选择「不使用云服务」。项目中的 `touristappid` 是导入占位值。
2. 点工具栏顶部的「预览」，手机微信扫码。选取相册/拍照、BLE 和 Wi-Fi 请在手机上验证。
3. 连接设备后，先用默认的「山间日落」点「发送当前帧」。再从动画中选「奶龙眨眼右瞥」，用「保存到设备」写入 Flash 槽。写槽时会提示覆盖所选槽原有内容。写入后按正式固件的场景操作播放保存内容。PNG 导出会打开手机的图片预览，可以长按保存。

## 对应固件

烧录 `ESP32C3_fluid_simulation` 的正常运行模式。分别启用需要用到的无线入口。USB 启动日志、Hello World 的无线测试固件和纯流体跑分固件有各自的用途。完整的无线编译选项见上一级 README。

- **BLE**。在 `Component config → Bluetooth` 启用 Bluetooth，选择 NimBLE Host 并启用 Security Manager，再在 `Wireless Studio connection` 勾选 `Bluetooth LE Studio connection`。小程序里搜索并连接 `ESP-FLUID`。首次可能弹出系统配对提示。若 Android 扫描为空，检查微信的蓝牙／附近设备权限，以及手机系统定位是否开启。也请关闭正在占用该板 BLE 连接的浏览器。
- **Wi-Fi**。在 `Wireless Studio connection` 勾选 `Wi-Fi hotspot for Studio`，设置 8–63 字节的 WPA2 热点密码。手机先从系统设置加入设备热点（默认 `ESP-FLUID`），没有互联网时保持连接，再在小程序里点击「连接 ESP-FLUID 热点」。默认设备地址是 `http://192.168.4.1`。
- **直显**支持 8 bit 灰度和 1 bit 黑白。**存入 Flash** 可选 4 bit 或 8 bit 灰度。两槽的像素容量分别是 15 KiB 和 7 KiB。前者可以存 128 帧 4 bit 或 64 帧 8 bit，后者可以存 59 帧 4 bit 或 29 帧 8 bit。

## 素材来源

预设沿用项目的 `pc/studio.html`。凯尔特三角改编自 AnonMoos 的公有领域作品 [Triquetra-Vesica-solid](https://commons.wikimedia.org/wiki/File:Triquetra-Vesica-solid.png)。加载转圈、旋转硬币、跑步小人使用 OpenGameArt 上的 CC0 素材 [Loading 16x16](https://opengameart.org/content/loading-16x16)、[Pixel Coins Asset](https://opengameart.org/content/pixel-coins-asset) 和 [Simple animated character 16x16](https://opengameart.org/content/simple-animated-character-16x16)。
