# 赛博鱼缸 · 赛博盒子

一块 ESP 开发板、一块 240 × 240 小方屏，就能在桌上养鱼。**ESP32-S3 版「赛博盒子」**还可以放烟花、种菜、逗猫、和狗狗玩飞盘，还能学认全天 88 个星座。开发板自己提供网页服务并绘制小屏画面，日常使用时 USB 只需供电。手机或电脑用浏览器打开控制台，关掉网页后小屏照常运行。

**[在线使用说明](https://bigsinger.github.io/cyber-fish/guide/)**　·　**[在线试玩](https://bigsinger.github.io/cyber-fish/demo/)**　·　**[S3 外接屏固件](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/firmware/esp32-s3-local.zip)**　·　**[小智 1.54 一体屏固件](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/firmware/esp32-s3-local-xiaozhi-154.zip)**　·　[接线照片](esp32-s3/docs/点屏与排障.md)　·　[安装与升级](esp32-s3/docs/编译与烧录.md)

| 海底世界 · 金龙鱼 | 经典字符鱼 · 动图 | 星露谷 · 像素背景 |
| :---: | :---: | :---: |
| ![深蓝海水中的金龙鱼、蓝吊鱼与章鱼](esp32-s3/docs/images/ocean.webp) | ![黑底青色的字符鱼群](esp32-s3/docs/images/ascii.webp) | ![星露谷的风车与鱼群](esp32-s3/docs/images/valley.webp) |

## 先选你的开发板

| 开发板与屏幕 | 能玩什么 | 验证状态与入口 |
| --- | --- | --- |
| **[ESP32-S3 N16R8](esp32-s3/README.md)** · 16 MiB 闪存、8 MiB PSRAM，1.54 英寸 ST7789 | 赛博盒子，六种玩法、全局轮换、共用组件、联网天气 | 已在实机升级和测试 · [S3 指南](esp32-s3/docs/README.md) |
| [ESP32-C3](esp32-c3/README.md) · 4 MiB 闪存、无 PSRAM，ST7789 | 浅湾，单鱼缸，基础版或扩展版，支持联网天气 | 已编译和桌面测试，待实机验收 · [C3 帮助](esp32-c3/使用说明.html) |
| [ESP8266 D1 mini](esp8266/portable/README.md) · 4 MiB 闪存，ST7789 | 浅湾，单鱼缸，基础版或扩展版，天气停用 | 已编译和桌面测试，待实机验收 · [8266 帮助](esp8266/portable/使用说明.html) |

**小智 1.54 英寸一体机**　请先[核对屏幕引脚](esp32-s3/docs/编译与烧录.md#使用预编译-zip)。已验证的接法使用 GPIO13 控制背光，无需拆壳改线。相同的芯片、屏幕尺寸或小智名称都不能单独确定接法。

**有喇叭的小智一体机**　确认 I²S 功放使用 BCLK 15、WS 16、数据 7 后，可选[扬声器扩展版固件](firmware/esp32-s3-local-speaker-xiaozhi-154.zip)。在[组件 → 语音声效](https://bigsinger.github.io/cyber-fish/guide/#sound)里可选 9 条 16 位预置音频和 1 首板上合成的《生日快乐》，也可以[上传 MP3 或 WAV](https://bigsinger.github.io/cyber-fish/guide/#upload)。手机或电脑完成转换，盒子断电后保留上传文件。还支持[独立每日闹钟](https://bigsinger.github.io/cyber-fish/guide/#alarm)和[电量估算](https://bigsinger.github.io/cyber-fish/guide/#power)，这些功能默认关闭。

**已经有店家 ESP8266 参考板？** 请看[原系统备份与恢复](esp8266/README.md)。该目录保存 FuBoTV 电子鱼缸 2.7 的加密备份和核对记录，恢复需要机主另存的密钥。浅湾移植版使用独立的接线和存档布局。三种芯片的固件不能互刷。

## 从开箱到第一条鱼

1. **还没有硬件**　用手机或电脑打开[在线试玩](https://bigsinger.github.io/cyber-fish/demo/)，点水面喂鱼，点顶部玩法名切换场景。无需下载，进度只存在当前浏览器，不会连接开发板。也可以[离线试玩](esp32-s3/docs/prototype/README.md)。
2. **手里是空白 S3**　先按[八线实物表](esp32-s3/docs/点屏与排障.md)接屏，再按[烧录指南](esp32-s3/docs/编译与烧录.md)选择空白板安装。已有存档的板子请走升级路径，先核对分区和资源包。
3. **屏幕已经有画面**　手机连接热点 **`cyber-fish`**，密码 **`12345678`**。提示无互联网时保持连接，打开 **[http://192.168.4.1/](http://192.168.4.1/)**。点顶部玩法名选择「赛博鱼缸」，轻点水面喂食。
4. **想让手机和电脑一起控制**　在热点下进入「设置 → 家庭网络」，连接家中 2.4 GHz Wi-Fi。复制显示的网址，切回家庭网络后打开。忘记地址时，在盒子运行中按住 **BOOT 约 3 秒**。

热点密码公开，建议在「设置」启用六位访问码。[在线使用说明](https://bigsinger.github.io/cyber-fish/guide/#connect)里有配网二维码。需要离线查阅时，可提前保存[单文件 HTML](esp32-s3/docs/赛博鱼缸使用说明.html)，或从固件 ZIP 中解压 `使用说明.html`。日常遥控请用开发板的网址。

## S3 的六种玩法

点下表的玩法名可以直接试玩。在控制台顶部切换玩法，前三个页签跟着变，后三个页签「组件、全局、设置」始终共用。

| 玩法 | 第一次试试 |
| --- | --- |
| [赛博鱼缸](https://bigsinger.github.io/cyber-fish/demo/#fish) | 选深蓝色「海底世界」，放一条金龙鱼。8 类共 29 个背景可搭配 9 种宠物画风。24 种伙伴可选，缸里能住 9 只，仓库能存 20 只。 |
| [赛博烟花](https://bigsinger.github.io/cyber-fish/demo/#fireworks) | 点夜空指定落点，或在「互动」点「压轴」看约 6 秒的烟花秀。[八种互动实机图](esp32-s3/docs/images/fire-interactions.jpg) |
| [赛博农场](https://bigsinger.github.io/cyber-fish/demo/#farm) | 选种子，点空地播种、点幼苗浇水，成熟后点地块收获。 |
| [赛博猫屋](https://bigsinger.github.io/cyber-fish/demo/#cats) | 点猫咪摸头，点空地召唤它们，再试试毛线球和追光。 |
| [赛博汪队](https://bigsinger.github.io/cyber-fish/demo/#dogs) | 挑选队员，玩接飞盘、握手、翻滚，用右下角相机保存合影。 |
| [赛博星海](https://bigsinger.github.io/cyber-fish/demo/#space) | 按六组浏览 [88 张星图](esp32-s3/docs/development/星图数据.md)。点星图沿线描星，点空处看流星，选「认星」隐藏答案。 |

![赛博星海实机输出的十二张星图，包含银蓝、琥珀和薄荷配色](esp32-s3/docs/images/sky-88.jpg)

上图由 S3 输出的 12 张画面拼合，按采集时的屏幕亮度补偿后压缩。星图用于学习辨认星形，不显示当地实时天象。

- **布置海底世界**　在「布置」第二排最右侧选择[海底世界](https://bigsinger.github.io/cyber-fish/guide/#decorate)。到「宠物 → 投放生物」挑珊瑚、海里的鱼（蓝吊鱼）、比奇堡（原创海底小镇）或金龙鱼。仿真章鱼也换了新造型。现在有 [10 种鱼能上钩](https://bigsinger.github.io/cyber-fish/guide/#fishing)，每竿钓起和脱钩的机会各半。
- **留在一个场景**　「全局」默认开启自动切换主题。鱼缸有 261 组搭配，六种玩法合计 336 组。想固定画面，依次关闭自动切换主题、自动换景和自动换画风。保留自动事件，鱼群或星空仍会活动。
- **做一张生日贺卡**　在「组件」选生日背景，将[大号蛋糕](https://bigsinger.github.io/cyber-fish/guide/#birthday)拖到画面下方，再勾选「爱心」烟花。9 种点缀最多同时摆放 3 件。在 240 × 240 的屏幕上，圣诞树高 160 像素，小、中、大号蛋糕分别宽 80、120、160 像素。想看完整的烟花秀，打开[组件 → 烟花效果](https://bigsinger.github.io/cyber-fish/guide/#global-fire)，点「清空」，再选「锦冠压轴」。
- **在任意玩法放烟花**　「烟花编排」和「烟花效果」共用 15 张图卡，分别保存选择。八种图卡会播放互动里的演出。试试「牡丹三连」的左右接力、「星环齐射」的五朵同开，或用「金色瀑布」给星空挂上一道光帘。
- **让文字和音乐一起播**　点蓝灰色标题栏展开「温馨提示」和「语音声效」，各自勾选内容，再分别点播放。可以让生日祝福按顺序循环，同时随机播放音乐。两个播放器独立切换和停止，也都可以全选或全不选。声效需要扬声器扩展版。
- **让蛋糕和圣诞树发声**　在扬声器扩展版开启「跟随互动」，点蛋糕播放欢呼和彩炮，点圣诞树播放圣诞铃铛。[生日音乐盒](esp32-s3/art/speaker/birthday.wav)包含一遍完整旋律。只勾这一条并点组内播放键即可循环，或让盒子按分钟轮播一组声效。
- **给家人留句话**　「组件 → 温馨提示」支持按类型勾选、逐行批量导入和随机播放。在同一条里写 `生日快乐\n愿你每天开心`，小屏会分两行显示。按回车可另写一条。开启「跟随当前玩法」后，当前玩法的提示会与勾选的通用、自建类型一起播放。点「全选」或「全不选」会退出跟随，清空勾选后立即停播，留言仍保留。
- **看预览和资源**　右上角「？」分别显示网页与实屏帧率。普通鱼缸支持 480 × 480 浏览器动画，其他玩法和带装饰的鱼缸同步 240 × 240 实屏。[本版实测与测试方法](esp32-s3/docs/development/赛博盒子实机升级.md)

**iPad 上点了玩法却没切换？** 新版改进了触屏菜单，也兼顾了旧版 Safari。先刷新页面。实机控制台由开发板提供，仍在用旧版固件时请先看[升级指南](esp32-s3/docs/编译与烧录.md)，再重新打开设备网址。

## 资料与开发

| 想做什么 | 从这里开始 |
| --- | --- |
| 下载固件、比较版本、验证校验和 | [发布包与写入地址](firmware/README.md) · [SHA-256 清单](firmware/SHA256SUMS) |
| 解决黑屏或只有背光 | [点屏与排障](esp32-s3/docs/点屏与排障.md) · [店家接线图对照](esp32-s3/docs/店家接线图.md) |
| 自己编译、修改源码 | [S3 源码入口](esp32-s3/README.md) · [编译与烧录](esp32-s3/docs/编译与烧录.md) · [开发记录](esp32-s3/docs/development/开发记录.md) |
| 做一个桌面底座 | [外壳、纸样与底座设计器](esp32-s3/docs/enclosure/README.md)，模型尚未打印试装 |
| 了解素材来源 | [自绘素材与参考项目](esp32-s3/docs/参考项目与素材.md) · [原厂美术归档和使用范围](assets/README.md) |

C3 与 ESP8266 移植版共用部分 S3 源码和网页。自行构建时请保留仓库目录结构，进入对应芯片目录执行命令。
