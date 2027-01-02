# 赛博盒子 · 选装与初装

自制扩展服务 ZIP 可在「插件 → 扩展插件」上传，不占用玩法槽位。见 [打包说明](../docs/development/通用插件宿主评估.md)。

小智 S3 有声引擎 4.14.0 在本机完成唤醒和普通话指令识别。用 Tools 预装 [ASR](plugins/asr.zip) 或在「插件」中安装，搭配 [MultiNet 5 Q8 中文模型](models/mn5q8-cn.zip)。需要持续监听请打开「开机自启」。朗读文字请另装 [TTS](plugins/tts.zip)。[安装与速度实测](../docs/development/4.12离线语音.md)。

[返回首页](../README.md) · [十四个玩法 ZIP](themes/) · [在线使用说明](https://bigsinger.github.io/cyber-fish/guide/#bundles) · [小智 S3 出厂镜像](firmware/)

**当前预编译包仅供小智 S3 使用。** C3 和 ESP8266 只维护[硬件适配源码](../ports/)，不要写入此目录里的 S3 镜像。

## 已有盒子，想换玩法

原生插件在 [plugins/](plugins/) 目录单独发行，按[安装说明](../docs/development/4.0原生插件.md)操作。[网络电台](plugins/radio.zip)支持[订阅同步与搜索](../docs/development/4.0网络电台.md#订阅目录与关键词搜索)，可播放 M3U、M3U8、MP3 和 AAC-LC。升级至 4.13 时，Tools 会同步调整 ASR 与电台的存储位置。升级后可从「预设电台 → 新闻」添加中国之声。[可播放格式与限制](../docs/development/4.0网络电台.md)。[calendar.zip](plugins/calendar.zip) 负责闹钟、农历、节气和节日提醒，可[更新调休](../docs/development/4.2日期时间.md)。三个原生包需要同一构建的有声引擎。旧版首次迁移请用配套 Tools 保留升级，不可只上传 ZIP。下表不包含插件占用。

[独立扩展](addons/)按需上传到「插件 → 扩展插件」。其中 [Wi-Fi 探人](../docs/development/4.2Wi-Fi探人.md) 仅供观察信号波动，固件、原生插件列表和刷机预装项均不包含它。

1. 到 [themes/](themes/) 选一个玩法。九个原生模块和五个 Lua 场景都在这个目录，无声版和扬声器版共用。
2. 打开盒子控制台，进入「全局 → 玩法主题」。新玩法点「＋ 添加主题」，已安装的玩法展开原条目点「更新」。直接选择 ZIP，无需解压。
3. 从首页顶部菜单切换到新玩法。想保留旧版，可在更新前先「导出」。全机只保留最近一次更新的回滚记录。

**兼容性请先看这里。** [赛博萌宠](themes/pets.zip)精简为 3 张图片背景，[信仰之光](themes/faith.zip)精简为 6 张，均保留空白、纯白、纯黑。两份新包都含 `scenes/mask.bin`，需先升级到 3.4.1。新版引擎也能继续使用原来带完整背景的模块包。只想让[赛博时钟](themes/clock.zip)显示日期和中文星期，支持场景时钟的 3.3 及以上引擎直接更新时钟包至 1.2.0 即可。

[赛博鱼缸运行包](themes/aquarium.zip)复用盒子上的固定图集。另有[含图集的完整包](https://raw.githubusercontent.com/bigsinger/cyber-fish/edec96dfc5ac2d032bea1d1defd497ce65e6c366/packages/full/aquarium.zip)，兼容布局的控制台只提取其中的运行包，图集不会重复占用玩法空间。[首次迁移和恢复说明](../docs/development/3.4独立鱼缸.md)

## 空板初装，选择引擎与资源

适用硬件为 **ESP32-S3 N16R8、1.54 英寸小智一体屏**。初装可直接选[无声单鱼缸镜像](firmware/esp32-s3-bank-aquarium.zip)或[有声九玩法镜像](firmware/esp32-s3-bank-speaker.zip)。自行组合时请保留下表的目录结构，使用同一版文件。

| 相对 `packages/` 的路径 | 用途 |
| --- | --- |
| [catalog.json](catalog.json) | 硬件、布局和离线选包清单。3.4.1 已移除单独的 SHA-256 清单，选包工具仍会核对所用文件与发行清单是否一致 |
| [common.zip](common.zip) | 两种引擎共用的底座，含基础图块、字模和鱼缸图集 |
| [engine.zip](engine.zip) | 无声引擎。默认只预装鱼缸，无需下载音频 |
| [engine-speaker.zip](engine-speaker.zip) 和 [audio.zip](audio.zip) | 适配带兼容 I²S 功放的小智。加 `--audio` 链接 2 段背景音频和 11 段声效，默认预装九个原生玩法 |
| [themes/](themes/) | `--include` 可从九个原生玩法中选择，参数使用文件名去掉 `.zip`。五个 Lua 场景在开机后通过控制台添加 |

引擎、公共底座与音频包只供电脑离线组合。已有扬声器版要添加自己的 MP3 或 WAV，请在「资源 → 语音声效」上传。[构建用素材](../engine/art/source/README.md)与本目录的发行 ZIP 用途不同，不能混用。

### 查空间、生成镜像

在仓库根目录按[构建依赖](../engine/requirements.txt)准备 Python、Pillow 和 zopfli。省略 `--out` 只核算，不写文件，也不连接设备。若使用单独下载的目录，可加 `--packages 路径`。

~~~powershell
python -B engine/pack.py --flash 16
python -B engine/pack.py --flash 16 --audio
python -B engine/pack.py --flash 16 --include aquarium space
python -B engine/pack.py --flash 16 --audio --include aquarium space --out E:\temp\cyberbox-first
~~~

前三条命令对应下表前三行。最后一条将有声鱼缸和星海的初装文件输出到新的空目录。

| 初装组合 | 玩法占用 | 玩法区剩余 | 总写入 |
| --- | ---: | ---: | ---: |
| 无声单鱼缸 | 90,112 B | 3,047,424 B | 2,948,772 B |
| 有声九个原生玩法 | 1,400,832 B | 1,736,704 B | 6,165,508 B |
| 无声鱼缸和星海 | 122,880 B | 3,014,656 B | 2,981,540 B |
| 有声单鱼缸 | 90,112 B | 3,047,424 B | 4,854,788 B |

每个 ZIP 独立按 4 KiB 向上取整。玩法区可用 3,137,536 B，双目录另外占 8,192 B，已计入总写入量。**九个原生玩法全装只需玩法区 A 段**，因此初装输出含 `bundles-a-0x860000.bin`，无需另找 B 段文件。继续上传五个 Lua 包时，盒子按需分配 B 段。

仅空板按文件名中的偏移写入实际输出的 BIN，不填充地址间的空隙。已有数据的设备请先看[迁移限制](../engine/README.md)，不要用出厂目录覆盖现有玩法。**分段合计小于 4 MiB 也仍需要 16 MiB 闪存和 8 MiB PSRAM**，固定资源的地址超出 4 MiB 范围。

[开发指南](../docs/development/README.md) · [玩法包规范](../docs/development/玩法包规范.md) · [离线选包测试](../engine/tests/test_packages.py)
