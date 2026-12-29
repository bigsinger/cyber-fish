# ESP8266 硬件适配

[统一入口与验证](../README.md) · [存档测试](tests/存档测试.md) · [独立参考板](reference/)

只保留 D1 mini 的显示、网络、闪存与持久化适配。用同一套引擎准备无声鱼缸。当前仅为源码，未编译本次平台固件，也未验证实物。

按 [D1 mini](https://docs.platformio.org/en/latest/boards/espressif8266/d1_mini.html) 编译，CPU 160 MHz，Flash 4 MiB DIO 40 MHz。接线为编译假设，需要在新板实测。断电后先核对丝印和屏幕供电要求。

| ST7789 | D1 mini |
| --- | --- |
| GND / VCC | GND / 3V3 |
| SCL / SDA | D5（GPIO14） / D7（GPIO13） |
| RST / DC | D0（GPIO16） / D2（GPIO4） |
| CS / BL | D1（GPIO5） / 3V3，限支持此接法的背光模块 |

软件约定可选常开按键接 GPIO0 与地。启动时保持松开。板子只有 RST 时可直接通过网页操作。热点 `CyberBox`，密码 `12345678`，访问 [直连控制台](http://192.168.4.1/)。配置家庭网络后使用屏幕上的 IP 或 [局域网域名](http://lagoon-8266.local/)。同名热点并存时请核对网页帮助中的芯片和版本。

本版程序从 `0x000000` 开始。保存区 `0x320000–0x32FFFF`，留言区 `0x330000–0x36FFFF`。它们位于 [4m1m 文件系统预留范围](https://arduino-esp8266.readthedocs.io/en/3.1.2/filesystem.html)内，不能再挂载或格式化该文件系统。本版无 OTA。旧店家系统不能直接按此布局升级，不能混用其 LittleFS 文件或恢复镜像。

CBR1 从 `0x0D0000` 开始，位于首个 1 MiB 的可映射窗口内。应用不得越过此地址。CBP2 从 `0x280000` 开始，按需分段读取。实际分段地址以同一次构建输出为准。
