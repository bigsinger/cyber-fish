# 赛博盒子 · 按需选装

[返回首页](../README.md) · [在线使用说明](https://bigsinger.github.io/cyber-fish/guide/#bank) · [整套出厂包](../firmware/engine/) · [引擎与资源布局](../engine/README.md)

## 3.4 扩展

[十四个主题](v3/)可在 3.4 上安装。九份原生 ZIP 含签名模块，养花、太阳系、壁炉、时钟和立方体是独立 Lua 包。鱼缸可选[含图集完整包](full/aquarium.zip)，首次升级请看[安装与恢复](../engine/docs/development/3.4独立鱼缸.md)。出厂镜像不预装五个 Lua 包。[先核对硬件和布局](../firmware/engine/)

## 已有盒子

在「全局 → 玩法主题」点「＋ 添加主题」，选中下表里的一个 ZIP，无需解压。已安装的玩法可展开后点「更新」。单包上限 1 MiB，更新时要为回滚留出空间。无声版和扬声器版共用下面九个运行包。

| 玩法 | 下载 v2.0.0 | 字节 | 画面来源 |
| --- | --- | ---: | --- |
| 赛博鱼缸 | [aquarium.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/aquarium.zip) | 88,842 | 独立签名模块、高清预览和菜单，复用固定图集 |
| 赛博烟花 | [fireworks.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/fireworks.zip) | 9,359 | 使用共享美术或程序绘制 |
| 赛博农场 | [farm.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/farm.zip) | 19,057 | 使用共享美术或程序绘制 |
| 赛博萌宠 | [pets.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/pets.zip) | 459,521 | 6 张包内底图 |
| 赛博草原 | [grassland.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/grassland.zip) | 228,689 | 3 张包内底图 |
| 赛博星海 | [space.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/space.zip) | 28,301 | 使用共享美术或程序绘制 |
| 赛博夜市 | [market.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/market.zip) | 277,460 | 3 张包内底图 |
| 赛博之城 | [city.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/city.zip) | 273,550 | 4 张包内底图 |
| 信仰之光 | [faith.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/packages/faith.zip) | 871,043 | 10 张包内底图 |

[校验下载文件](SHA256SUMS) · [自制玩法包](../engine/docs/development/玩法包规范.md) · [查看操作步骤](https://bigsinger.github.io/cyber-fish/guide/#bundles)

每个运行包指定渲染器、初始元素和八项互动的时长。九个签名模块包还包含专属逻辑、网页控件资料与预览差分。鱼缸、烟花、农场、星海复用已装好的图集或程序绘图，其余五个玩法共带 26 张底图。官方玩法有 9 个固定位置，自定义玩法有 7 个位置，实际可装数量取决于剩余空间。

更新仅保留全机最近一次回滚记录。删除前可导出 ZIP，删除会释放运行包占用的空间，固定资源仍保留在设备上。

## 空板按空间组合

适用于 **ESP32-S3 N16R8、1.54 英寸小智一体屏**。先核对引脚和布局，下载同一版的 [catalog.json](catalog.json)、[common.zip](common.zip) 以及上表中需要的玩法。再按设备选择一行。

| 设备 | 还要下载 | 组合参数 |
| --- | --- | --- |
| 无喇叭或不需要声音 | [engine.zip](engine.zip) | 默认只预装[赛博鱼缸](aquarium.zip)，无需音频文件 |
| 带兼容 I²S 功放，使用音效、MP3 和闹钟 | [engine-speaker.zip](engine-speaker.zip) 和 [audio.zip](audio.zip) | `--audio` 默认预装全部九个玩法，无需下载无声引擎 |

- **引擎**包含引导、分区表、应用、控制台和浏览器公共绘图模块。两种小智使用不同的应用和固定映射布局。请勿单独替换其中一段。
- **公共底座**包含无声的固定映射、基础图块及鱼缸图集。按类别查看源素材请到[扬声器版构建目录](../assets/bundles/)。两处同名 ZIP 的内容和用途不同。
- **可选音频**包含 2 段背景音频和 11 段声效，保留原始 WAV。电脑将声音与公共底座重新链接，核对结果与有声原厂镜像的校验值。无声组合不读取这两个可选 ZIP。
- **玩法**按 4 KiB 一页分配，鱼缸和星海两款共占 118,784 B，九款全装占 2,269,184 B。上述数字都不含 8,192 B 双目录。少装玩法能给自定义包留空间。

已有扬声器版设备要上传自己的 MP3、WAV，请在「资源 → 语音声效」操作。引擎、公共底座及 `audio.zip` 仅供电脑离线组合，不能上传到控制台。

### 查询大小和生成镜像

在仓库根目录安装[构建依赖](../engine/requirements.txt)。只运行选包工具需要 Python、Pillow 和 zopfli。下载的 ZIP 放在本目录，或通过 `--packages 目录` 指定。省略 `--out` 时只校验并显示预算。

~~~powershell
python -B engine/pack.py --flash 16
python -B engine/pack.py --flash 16 --audio
python -B engine/pack.py --flash 16 --include aquarium space
python -B engine/pack.py --flash 16 --include aquarium space --audio --out E:\temp\cyberbox-first
~~~

第一条只选无声鱼缸，第二条选有声九玩法。第三、四条用 `--include` 指定鱼缸与星海，分别核算无声版、输出有声版分段。要只装无声鱼缸并生成镜像，可给第一条命令加 `--out` 和一个空目录。

[直接下载无声单鱼缸初装 ZIP](../firmware/engine/esp32-s3-bank-aquarium.zip)。只预装鱼缸时，无声版总写入 2,932,068 B，扬声器版总写入 4,455,476 B。**两种配置都需要 16 MiB 分区布局和 8 MiB PSRAM。** 即使分段之和小于 4 MiB，固定映射和图集地址也超出 4 MiB 闪存范围。[查看分区和内存分析](../engine/README.md)

空板按文件名中的十六进制偏移逐段写入，只写输出中实际存在的 BIN。请勿填充段间空洞或用出厂目录覆盖已有玩法和个人资源。已有设备先看[迁移限制](../engine/README.md)。

要自行构建两种配置，参阅[开发指南](../engine/docs/development/README.md)。离线回归用 `python -B engine/tests/test_packages.py`，脚本不连接开发板。
