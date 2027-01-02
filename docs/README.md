# 赛博盒子 4.14.0 文档

**[打开图文使用手册](https://bigsinger.github.io/cyber-fish/guide/)** · [在线试玩](https://bigsinger.github.io/cyber-fish/demo/) · [项目首页](../README.md)

## 第一次拿到盒子

先在手机或电脑上打开手册，按「第一次连接」操作。手册右上角可以搜索，在手机上点「目录」跳章。在线试玩只模拟早期九种玩法，控制实机要打开盒子自己的网址。

准备断网使用时，先下载[单文件 HTML 手册](https://raw.githubusercontent.com/bigsinger/cyber-fish/main/docs/赛博鱼缸使用说明.html)，或解压正式固件包后打开 `使用说明.html`。正文、搜索、二维码和图例都在文件里。仓库沿用[原来的文件名](赛博鱼缸使用说明.html)，旧链接和章节书签仍然能用。

| 想做什么 | 直接查看 |
| --- | --- |
| 手机遥控、找回网址、查访问码 | [第一次连接](https://bigsinger.github.io/cyber-fish/guide/#connect) · [家庭网络](https://bigsinger.github.io/cyber-fish/guide/#lan) · [BOOT 按键表](https://bigsinger.github.io/cyber-fish/guide/#keys) |
| 布置画面、选一种玩法 | [布置金龙鱼](https://bigsinger.github.io/cyber-fish/guide/#layout) · [十四种玩法](https://bigsinger.github.io/cyber-fish/guide/#themes) · [触发动作](https://bigsinger.github.io/cyber-fish/guide/#interact) · [添加玩法包](https://bigsinger.github.io/cyber-fish/guide/#bundles) |
| 用自己的图片、声音和祝福 | [管理分类](https://bigsinger.github.io/cyber-fish/guide/#resources) · [点缀](https://bigsinger.github.io/cyber-fish/guide/#scene-decor) · [换行与批量导入](https://bigsinger.github.io/cyber-fish/guide/#write-note) · [上传音频](https://bigsinger.github.io/cyber-fish/guide/#upload) · [生日贺卡](https://bigsinger.github.io/cyber-fish/guide/#birthday) |
| 定闹钟、记生日、每月提醒 | [安装和自启](https://bigsinger.github.io/cyber-fish/guide/#plugins) · [设闹钟](https://bigsinger.github.io/cyber-fish/guide/#alarm) · [日程与提醒](https://bigsinger.github.io/cyber-fish/guide/#repeats) · [更新调休](https://bigsinger.github.io/cyber-fish/guide/#calendar) |
| 听广播、朗读、语音控制 | [同步与搜索电台](https://bigsinger.github.io/cyber-fish/guide/#radio-subscribe) · [电台闹钟](https://bigsinger.github.io/cyber-fish/guide/#radio-alarm) · [用 M3U8 听中国之声](https://bigsinger.github.io/cyber-fish/guide/#radio-formats) · [网络电台目录](网络电台目录.md) · [TTS 朗读](https://bigsinger.github.io/cyber-fish/guide/#tts) · [ASR 离线口令](https://bigsinger.github.io/cyber-fish/guide/#asr) |
| 固定画面、校时、调亮度、夜间静音 | [自动轮换](https://bigsinger.github.io/cyber-fish/guide/#fixed) · [屏幕和音量](https://bigsinger.github.io/cyber-fish/guide/#screen) · [免打扰](https://bigsinger.github.io/cyber-fish/guide/#quiet) |
| 排查连不上、没画面、没声音 | [常见问题](https://bigsinger.github.io/cyber-fish/guide/#help) · [恢复默认配置](https://bigsinger.github.io/cyber-fish/guide/#reset-config) · [S3 设备速查](设备指南.md) |

## 安装、换机与硬件

| 设备或任务 | 入口 |
| --- | --- |
| 小智 1.54 英寸一体屏 S3 N16R8 | [安装、备份和换机](https://bigsinger.github.io/cyber-fish/guide/#upgrade) · [Windows 一键工具](../tools/) · [固件及使用范围](../packages/firmware/) |
| 已有系统，只想增加功能 | [玩法 ZIP](../packages/themes/) · [原生插件](../packages/plugins/) · [识别模型](../packages/models/) · [可选扩展](../packages/addons/) |
| 自己组装 ST7789 屏幕 | [点屏与排障](点屏与排障.md) · [店家接线图](店家接线图.md) · [编译与烧录](编译与烧录.md) |
| 外壳与分光镜 | [设计参考](enclosure/) · [纸样](enclosure/纸样.html) · [底座设计器](enclosure/底座设计器.html)。请先核对尺寸，尚未验证打印装配 |
| C3、ESP8266 和店家参考板 | [移植现状](../ports/) · [店家参考固件](../ports/esp8266/reference/)。新版 4 MiB 方案只提供源码，不能直接刷 S3 包 |

## 开发与归档

- 准备改代码时，从[开发指南](development/)选择任务。另有[引擎与构建](../engine/)、[玩法规范](development/玩法包规范.md)、[Lua 接口](development/3.4Lua接口.md)、[原生插件](development/4.0原生插件.md)和[发布包说明](../packages/)。
- 查数据和依据时，参阅[离线语音实测](development/4.12离线语音.md)、[中文语音识别选型](中文离线语音识别选型.md)、[性能采样](development/性能采样.md)、[参考项目与素材](参考项目与素材.md)和[原始素材说明](../engine/art/source/)。
- [历史记录](history/)按阶段保留旧界面、测量值和设计取舍。[试玩指南](prototype/README.md)只用于浏览器模拟器。操作当前设备请以 4.14.0 手册为准。
