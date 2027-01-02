# 赛博盒子引擎

[3.4 独立鱼缸、迁移和性能](../docs/development/3.4独立鱼缸.md) · [Lua 接口与示例](../docs/development/3.4Lua接口.md) · [四个新增场景](../docs/development/3.3四个Lua玩法.md)

[渲染与设备源码](src/) · [网页控制台](web/) · [开发指南](../docs/development/) · [S3 主工程](../docs/设备指南.md) · [4 MiB 适配](../ports/)

共享鱼缸逻辑、主题解析、资源链接和发行工具由本目录维护。使用 [build_bank.py](tools/build_bank.py) 的 `--hardware` 参数选择硬件。接线或迁移先看[安装指南](../docs/编译与烧录.md)。

## 4.14.0 插件

[网络电台](../docs/development/4.0网络电台.md)支持 M3U 与分段直播 M3U8。普通清单取首个可解析的地址。HLS 会解析主清单，按序号刷新媒体清单，边接收边播放。TS 解包和 [AAC-LC 解码](third_party/radioaac/README.md)随电台插件安装。原 MP3 直播继续复用帧缓冲和输出任务。

订阅电台由[浏览器解析与检索](web/radiofeed.js)。[订阅接口](plugins/radio/feedhttp.h)按需读取[闪存缓存](plugins/radio/feedstore.h)，直播任务只取选中的地址，不持有整个目录。新版 Tools 能识别 `CB-RADIO-FEED-1` 及共享页的归属，保留升级和换机会检查目标是否能读取订阅。

首次从 4.12 升级请使用同一次发行的 Tools、有声引擎及原生插件。电台主区从原来的 64 KiB 扩至 256 KiB，备用区同时调整。Tools 会在写入前核对布局和已安装的插件，详情见[原生插件](../docs/development/4.0原生插件.md)。

[TTS 独立 C 服务](plugins/tts/)使用独立的 TTS1 入口，不需要小智云账号。合成模型与字典只随 [tts.zip](../packages/plugins/tts.zip) 交付。构建此 ZIP 需要 Node.js 和 S3 工具链。

有声版首次构建还需要 [ESP-IDF 4.4.7 对应的 lwIP 子模块](https://github.com/espressif/esp-lwip/tree/a45be9e438f6cf9c54ec150581819c3b95d5af6b)。[准备脚本](tools/radio_net.py)下载并核对七个源文件，缓存在构建目录的 `radio-net`。离线构建可把环境变量 `CYBERBOX_LWIP_SRC` 指向该版本仓库的 `src` 目录。无需更改本机 SDK。切换 SDK 时须复查头文件、控制块布局及链接对象，详见[网络电台](../docs/development/4.0网络电台.md)。

语音和电台都通过[公共转写清理器](src/spokentext.h)解析文本。按需加载的电台插件包含[台名匹配器](src/stationmatch.h)，只在包含电台关键词的语句进入时匹配已保存的目录。电台闹钟不设截止时间，本地响铃和普通日历提醒沿用各自的计时规则。

[日历与电台调度](src/calendarstream.h)在宿主中检查插件状态，只有到点才查目录。网络任务和解码器由电台复用，日历只保存台站的引用与本地备用音。无电台的设备仍可使用本地闹钟。[设置与离线验收](../docs/development/4.2日期时间.md)

设备网页不再用域名清单规定哪些服务可以连接。测试时检查实际响应头，确保没有 `connect-src` 及回退用的 `default-src`。保留访问码和局域网写入校验。日历使用的两个下载地址只用于获取调休表，网络电台使用用户保存的地址。浏览器自身的跨域检查仍然生效。

[通用 ZIP 服务宿主与 Lua API](../docs/development/通用插件宿主评估.md) · [扩展打包工具](tools/addon_pack.py)

[插件区与构建流程](../docs/development/4.0原生插件.md) · [网络电台](../docs/development/4.0网络电台.md) · [日期时间](../docs/development/4.2日期时间.md) · [可选 Lua 扩展示例](../docs/development/4.2Wi-Fi探人.md)

原生服务与引擎按同次构建绑定。请使用配套 Tools 保留升级。程序只映射语音、电台、日期时间三个执行区。脚本扩展从独立 ZIP 安装，源码与安装包分别在 [addons](../addons/) 和 [packages/addons](../packages/addons/)，不参加固件构建。

有声版的[离线识别](../docs/development/4.12离线语音.md)由 WakeNet9 唤醒，收音时运行 MultiNet 5 Q8。ASR、网络电台、日期时间使用本次引擎构建签发的插件，TTS 通过 TTS1 单独替换。将 `packages/models/mn5q8-cn.zip` 保留在插件目录的同级。

[指令映射](config/voice-commands.txt)在构建时进入有声版。[词表生成器](plugins/asr/words.h)根据已安装主题、互动、用户规则和台名登记本地中文词条。得到命令编号后仍交给[原匹配器](src/voiceintent.h)。

## 3.4.1 引擎与玩法扩展

[壁炉性能、精简背景与升级](../docs/development/3.4.1壁炉与精简主题.md) · [玩法 ZIP](../packages/themes/)

同一台设备上，时钟更新只需替换 ZIP。精简背景、壁炉加速与全局静音需要 3.4.1 应用。支持原来完整背景的包。

[升级与十个玩法实测](../docs/development/3.2独立玩法与实测.md) · [动画和粒子](../themes/lantern/) · [公共与主题资源引用](../docs/development/统一资源引用.md)

[通用场景协议与制作步骤](../docs/development/3.0玩法开发.md) · [赛博养花](../themes/garden/) · [十四个玩法 ZIP](../packages/themes/) · [小智 S3 实测](../docs/development/3.0实机验证.md) · [4 MiB 编译核算](../docs/history/3.0小容量评估.md)

养花的 Lua 与精灵图不进应用镜像。SCN3 通用场景使用设备端结算、网页本地绘制的[实时预览](../docs/history/通用场景预览实测.md)。[引擎能力与演进](../docs/development/引擎能力与演进.md)说明不同主题包能独立定义哪些行为。九个原生玩法的签名模块和对应预览均已移入 ZIP。五个通用场景使用 Lua 和数据表。按需升级到 PLY3 策略包后，动作标题、部分调度和触摸映射随包更新。CBP2 保持原来的目录布局，CBR1 继续供应原生渲染和共享资源。

## 通用资源框架 · CBR1

[项目首页](../README.md) · [十个资源包与清单](art/source/README.md) · [小智 S3 开发版](../packages/firmware/) · [在线使用说明](https://bigsinger.github.io/cyber-fish/guide/#bank)

[小智一体屏固件](../packages/firmware/)采用独立资源分区。旧版首次迁移请先核对分区表，参见[同机迁移记录](../docs/history/CBR1实机对比.md)。C3 和 ESP8266 共用这一构建入口，目前仅维护[无声鱼缸源码](../ports/)。

## 统一选包入口

[packages](../packages/) 默认提供**无声单鱼缸**。带喇叭的小智可选装声音和九个玩法。最少下载 `catalog.json`、`engine.zip`、`common.zip` 和一个玩法 ZIP 即可在电脑上组合。无喇叭的设备不用下载 `audio.zip` 或 `engine-speaker.zip`，工具默认也不读取它们。

| 使用方式 | 引擎 | 固定资源 | 玩法 |
| --- | --- | --- | --- |
| 无声，默认 | `engine.zip` | `common.zip` | 按需下载 |
| 扬声器，加 `--audio` | `engine-speaker.zip` | `common.zip` 和 `audio.zip` | 与无声版通用 |

请从同一份发行清单取包。以下命令在仓库根目录运行，默认只核算空间。最后一条给**空板**生成初始化分段。

    python -B engine/pack.py --flash 16
    python -B engine/quiet_fish.py --out E:\temp\cyberbox-quiet-release
    python -B engine/pack.py --include farm space --flash 16 --audio
    python -B engine/pack.py --audio --hardware s3-speaker --out E:\temp\cyberbox-first

`--include` 省略时无声版只装赛博鱼缸，扬声器版预装全部九款玩法。可用 `--packages 路径` 指定另一份发行目录。`--hardware` 检查选中的引擎，无声用 `s3-xiaozhi`，有声用 `s3-speaker`。旧版单机型目录仍按清单的原始能力组合，已有声音的旧底座不会自动变小。

### 声音包怎样复用底座

- 默认底座只有 49 个只读映射项，布局号 `543b9e52`。无声应用编译时关闭扬声器支持。
- `audio.zip` 按“音频”和“声效”分两类，收录 2 段背景音频、11 段声效，共 13 个原始 WAV，包含草原、夜市、之城专属声音。玩法运行包不重复存放这些文件。
- 选择 `--audio` 后，工具按 `catalog.json` 中的顺序取出公共数据和 WAV，调用同一个 CBR1 链接器重建目录、对齐与校验值。生成的 62 项有声映射必须与扬声器出厂镜像的长度和 SHA-256 匹配，布局号为 `88b6bf4e`。图集和玩法库直接复用。
- `audio.zip` 只供电脑离线组装，不能在“全局 → 玩法主题”里安装。无声和有声的应用与固定映射须成对保留。已有扬声器设备增删个人音频请使用“资源 → 语音声效”，增删玩法请使用“全局 → 玩法主题”，不要重写出厂目录。

## 构建用的素材包

下表的十个 ZIP 由有声 S3 构建生成在 `$work\resources` 中。公共包和三个玩法源包包含原音频。统一发行时提取到 `packages/audio.zip`，无声设备只用 `packages/common.zip`。详见[素材来源](art/source/)。


- `common.zip` 按 **图片、语录、音频、声效** 分目录。收录跨玩法的点缀、节日图、预览图、共用字模、六类通用文案、两段背景音频和八种共享声效。鱼缸用得到的气泡、其他玩法也能选用的烟花等都只存一份。
- 每个主题 ZIP 依赖公共包，带有该玩法的语录、专属图块或星图、专用声音和一份 `play.zip`。例如草原、夜市、之城各自带一段只供该场景动作使用的声音。鱼缸保留原背景帧、田园宠物、预览 PNG 与鱼群图集。纯程序绘制的元素没有多余位图。
- `语录/*.txt` 是 UTF-8 可读副本，一行一句。可以复制到控制台的“资源 → 温馨提示”。`.phr` 是小屏读取的相对偏移表、字模编号和正文。TXT 不写入闪存，直接编辑 ZIP 会使校验失效。更换内置内容需要从源素材重新构建。
- 小智 3.4 的 `play.zip` 可含 `play.bin` 和 `view.bin`。设备按需加载一个签名原生模块，浏览器装入对应的预览和控件。公共绘图、控制台框架和预览底座在程序内。设备里的个人留言、联网配置、上传音频和自定义点缀不进入发行包。

### 下载大小和可删除空间

下表是小智扬声器版 `88b6bf4e`，单位为字节。ZIP 大小包含目录、说明和人读文本。固定映射净载荷、基础图块和运行包分区分别计量，不能把外层 ZIP 再加一次。玩法库按 4 KiB 扇区分配，更新还需要暂存新包。

| 包 | 下载 ZIP | 固定映射净载荷 | 基础图块及索引 | 可装卸的 play.zip |
| --- | ---: | ---: | ---: | ---: |
| 公共 common | 1,370,128 | 1,307,252 | 55,888 | — |
| 鱼缸 aquarium | 994,935 | 578,615 | 319,844 | 89,402 |
| 烟花 fireworks | 79,609 | 888 | 67,428 | 9,919 |
| 农场 farm | 55,294 | 888 | 32,260 | 19,617 |
| 萌宠 pets | 335,935 | 1,791 | 155,892 | 176,176 |
| 草原 grassland | 314,387 | 84,126 | 0 | 229,249 |
| 星海 space | 143,614 | 112,941 | 645 | 28,861 |
| 夜市 market | 356,743 | 77,720 | 0 | 278,020 |
| 之城 city | 365,721 | 90,565 | 0 | 274,110 |
| 信仰之光 faith | 330,287 | 870 | 0 | 328,533 |

**删除鱼缸能释放多少？** 3.4 鱼缸运行包占 22 个扇区，即 88 KiB。删除后模拟和预览停止，同版共用的固定美术仍留在 CBR1 与 CFZ2。最后一包删除后可从网页重新添加。新版信仰之光另带六张底图，删除可腾出更多玩法空间。

## 手机上怎么用

1. 进入“全局 → 玩法主题”。看到“固定素材”和布局号，才可用对应版本的外层主题 ZIP。新版[独立运行包](../packages/themes/)中的六套常规模块需 3.2 或更新引擎，鱼缸需 3.4，精简版萌宠和信仰之光需 3.4.1。
2. 选择“添加主题”，或在已有玩法中点“更新”。同布局的外层包最多 4 MiB，浏览器取出 `play.zip`，显示写入量并等待确认。也可以直接选择不超过 1 MiB 的独立运行包。
3. 添加、删除、导出和回滚操作只影响运行包。公共包不能通过这个入口覆盖。网页显示的固定区用量只统计 `resources`，另两份基础图集按下表单列。
4. 编辑语录或上传点缀，继续用“资源”页。扬声器版还支持上传个人 MP3 和 WAV。更换底图或增加同类玩法可沿用[运行包规范](../docs/development/玩法包规范.md)。

## 数据怎样进固件

`原始美术与文案 → 公共包 + 主题包 → 电脑校验、重组 → Flash 只读映射及玩法库`

[链接器](resourcebank.py)维护一份 `plan.json`，记录机型、必选玩法、资源 ID、归属、路径、大小、CRC32 和 SHA-256。每个 ZIP 首项是 `resource.json`，主题第二项是原版运行包。各项使用 ZIP_STORED，图块保留已有压缩，音频可直接取样。构建端按清单校验，不把外部路径解压到磁盘。八位布局号用来避免混装，不提供发布者身份认证，请从可信仓库下载。

[读取层](resource_bank.h)使用 32 字节头、每项 8 字节目录、16 字节对齐及玩法位图。映射前检查机型对应的布局、大小、头校验和必选项，映射后验证整区、偏移、长度及每项 CRC。启动时一次绑定，正常绘制和播放时直接使用映射地址。映射失败会停在初始化前并向串口提示，避免继续解引用无效素材。底层使用 [ESP-IDF Flash 映射接口](https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-reference/storage/spi_flash.html)。

**当前边界**　通用链接器由各机型声明 1 到 16 个主题 ID 和顺序，能让可选主题保留空槽，可在同一套映射定义下只装某个集合。S3 当前的原生图集、跨场景引用和闹钟仍有固定依赖，`required` 保留九个主题。S3 可按需预装运行包，生成固定区时仍需十个 ZIP。SCN3 可用图集、规则和 Lua 添加独立玩法。全新的硬件和绘图接口仍要扩展 C++。未来低配板可以复用清单、目录、校验和选包机制，自行适配精简图像及硬件读取方式。

## 离线重组与验证

以下命令在仓库根目录执行。重组现有发行包不需要开发板或 PlatformIO。原始十包按需生成到仓库外的工作目录。

~~~powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
python -m pip install -r engine/requirements.txt
python -B engine/tests/checks/bank_delivery.py
python -B engine/pack.py --flash 16 --audio
python -B engine/pack.py --flash 16 --include aquarium
~~~

九个原生玩法全装时重组得到四段资源数据。只预装鱼缸时 `bundles-a` 为 98,304 B，其中 8,192 B 为双目录，第二段为空而省略。固定资源与全装相同。模拟空板下玩法可用空间从 3,047,424 B 变到补齐九包后的 1,687,552 B。初装参数只适合空板，日常切换用网页，不能靠重写目录保留已有包。

### 从源码构建

~~~powershell
$work = 'E:\temp\cyberbox-bank-speaker'
python -B engine/tools/build_bank.py --hardware s3-speaker --local-art --work $work
python -B engine/tests/test_resourcebank.py
python -B engine/tests/checks/test_split_art.py --prepared $work --archive "$work\art\themes.cfz"
python -B engine/tests/checks/resource_content.py --prepared $work
python -B engine/tests/checks/sparse_bundles.py --prepared $work
node engine/tests/checks/box-ui.cjs $work --bundles --bank
node engine/tests/checks/box-ui.cjs $work --bundles --bank --ipad
~~~

构建生成 `packages/`、`resources/`、`art/` 和 `release/`。添加 `--prepare-only` 可跳过固件编译和发行。以后需要检查原始十包时可在 PowerShell 里设置 `$env:CYBERBOX_BANK_RESOURCES = "$work\resources"` 后再次运行 `bank_delivery.py`。外接屏用 `--hardware s3-external`。省略 `--local-art` 可使用自绘素材。

### 生成可选声音的发行目录

上面只构建了扬声器版。再以同一份源码、相同美术参数构建无声版，使用双目标发行命令生成新目录。

~~~powershell
$silent = 'E:\temp\cyberbox-bank-silent'
$out = 'E:\temp\cyberbox-paired'
python -B engine/tools/build_bank.py --hardware s3-xiaozhi --local-art --work $silent
python -B engine/pack.py --publish-pair $silent $work --out $out
$env:CYBERBOX_TEST_PACKAGES = $out
$env:CYBERBOX_SILENT_ZIP = "$silent\release\esp32-s3-bank-xiaozhi.zip"
$env:CYBERBOX_SPEAKER_ZIP = "$work\release\esp32-s3-bank-speaker.zip"
python -B engine/tests/test_packages.py -v
~~~

单独构建 `xiaozhi` 时，工作目录中的 `packages/` 可直接作为纯无声发行目录。双目标发行会核对两份出厂包、映射次序、固定美术和玩法库，拒绝混装。测试用两套原厂 ZIP 逐段比对七个 BIN，检查原始 WAV、选装缺件、校验失败及容量拦截。测试不连接串口。

## 预览同步与延迟回归

原生玩法和 SCN3 场景共用 [worldsync.js](web/worldsync.js)。浏览器按实屏时钟绘制，设备只需同步状态。等待新包时，同一场景可沿用上一次状态最多 1.45 秒。普通鱼缸页面单独重取最新位姿。遇到换包、重设画风、暂停、实屏独占或访问失效，不续绘旧场景。

在同一台小智 S3 上固定「赛博壁炉」第一个背景，用同一浏览器分别加载改动前后的预览同步代码。每组观测 18 秒，给第 55 次状态请求额外增加 750 毫秒延迟。两组实屏均为 39.8 帧/秒。旧版网页最长绘制间隔 398 毫秒，新版 15 毫秒。该值为本次浏览器画布绘制间隔，受本机刷新率和网络影响，不代表设备每秒传输了相同数量的完整画面。可用 [延迟回归测试](tests/checks/farm-sky-live.cjs) 离线检查超时重试、长时间失联与切换隔离。

## 小智 S3 容量

4.14.0 有声应用 1,842,784 B，应用分区 1,900,544 B，余 57,760 B。静态 RAM 93,244 B，电台镜像 167,835 B，独立 ASR 镜像 465,776 B，独立模型包 2,207,455 B。模型区不占玩法与用户资源空间。

### 历史基线 · 3.4.1

同一套 16 MiB 硬件、原厂鱼缸美术和扬声器配置，按实际 BIN 长度对比。旧基线为 2.0 的 `99ed791`。

| 项目 | 2.0 稳定版 | CBR1 开发版 |
| --- | ---: | ---: |
| 应用 BIN | 3,968,480 B | 1,456,560 B |
| 只读映射区 | 以上应用已含 | 2,256,602 B |
| 基础 CBX1 | 628,247 B | 313,254 B |
| 鱼缸 CFZ2 | 319,844 B | 319,844 B |
| 初装玩法库 | 1,937,408 B | 1,458,176 B |
| 含引导和分区的 BIN 合计 | 6,871,083 B | 5,821,540 B |
| 逐段按扇区向上取整 | 6,881,280 B | 5,832,704 B |

应用缩小 63.30%，仍余 2,672,208 B，固定映射区仍余 1,937,702 B，两者不能合并计作应用余量。清掉 103 个已停用的美术槽，保留 42 个使用中的图块和旧编号。计入映射、目录和代码开销后，BIN 净减 1,049,543 B，按扇区少写 1,024 KiB。静态 RAM 报告为 80,752 / 327,680 B，运行堆、PSRAM、实屏帧率和网页预览见[3.4.1 优化记录](../docs/development/3.4.1壁炉与精简主题.md)、[3.4 独立鱼缸](../docs/development/3.4独立鱼缸.md)、[3.2 模块版](../docs/development/3.2独立玩法与实测.md)、[3.0 实机对比](../docs/development/3.0实机验证.md)、[星海和鱼缸叠加复测](../docs/history/星海鱼缸叠加优化.md)、[九玩法网页预览](../docs/history/农场星海与组件实测.md)和[初版拆包对比](../docs/history/CBR1实机对比.md)。本轮没有测试声音和启动耗时。

### 只适用于 S3 N16R8 的分区

| 起始地址 | 内容 | 迁移限制 |
| --- | --- | --- |
| `0x000000`、`0x008000` | 引导、分区表 | 引导与基线相同，分区表有变 |
| `0x009000`、`0x00F000` | NVS、PHY | 不写入，不额外写 `boot_app0` 到 `0xE000` |
| `0x010000` | 4.12 起有声版应用容量 `0x1D0000`，无声版 `0x3F0000` | 与同版分区、固定资源、图集配套 |
| `0x1E0000` | 4.12 起有声版 `mnmodel`，容量 `0x220000` | 旧版和无声版这里仍属应用区。使用 [Tools](../tools/) 核对并迁移 |
| `0x400000` | CBR1，容量 4 MiB | 从旧应用区尾部划出 |
| `0x800000` | CFZ2，预留 384 KiB | 当前与基线一致，仍需核对 |
| `0x860000` | 玩法库 A | 只供空板初装 |
| `0xA00000` | 留言与个人数据 | 保留 |
| `0xB00000` | CBX1，预留 640 KiB | CRC 已变化，必须配套 |
| `0xBA0000` | 玩法库 B | 只供空板初装 |
| `0xD00000` | 上传音频，3 MiB | 保留 |

**现有设备请先备份，避免全片擦除、合并填洞写入或直接写出厂玩法库。** 当前空板首次使用七个 BIN。已有同款 2.0 设备需要核对旧分区、板型、引导、背景和数据情况，按同版分区表、应用、CBR1 及 CBX1 成套迁移。写入出厂玩法库会覆盖安装目录、回滚记录和自定义点缀。恢复旧版同样要求成套恢复。

## 为什么无声版小于 4 MiB 仍不能直接刷到 4 MiB 板子

以下比较基于 3.4.1，不含 3.6.0 的对话与中文音库。

**无声单鱼缸的分段净载荷已经小于 4 MiB，但当前镜像仍需 16 MiB 的分区表。** 现有固定映射从 `0x400000` 开始，恰好越过 4 MiB 闪存的末尾。直接刷入会缺少固定资源、图集和玩法库。`--flash 4` 会在输出前拒绝这两种配置。

| 只装鱼缸，单位 B | 无声小智 | 小智扬声器 |
| --- | ---: | ---: |
| 引导、分区表、应用 | 1,403,056 | 1,473,664 |
| CBR1 固定映射 | 803,242 | 2,256,602 |
| 基础图块和鱼缸图集 | 633,098 | 633,098 |
| 双目录 | 8,192 | 8,192 |
| 鱼缸运行包占 22 页 | 90,112 | 90,112 |
| 分段合计 | **2,937,700** | **4,461,668** |
| 与 4,194,304 B 相比 | 少 1,256,604 | 多 267,364 |
| 改为预装九玩法时的总量 | 4,297,572 | 5,821,540 |

两套原生构建中，移除音频 604,888 B、声效 848,324 B 和对应目录及对齐 148 B，固定映射净减 1,453,360 B。无声引擎再减少 70,608 B，单鱼缸总共少写 1,523,968 B。净载荷未计入地址空隙、用户数据和擦除对齐，不能把差值当作实际剩余空间。复核命令如下。

    python -B engine/pack.py --include aquarium
    python -B engine/pack.py --include aquarium --audio
    python -B engine/pack.py --include aquarium --flash 4

要让 4 MiB 板子使用此框架，还要解决三件事。

1. **调整分区**。把固定映射、图集和玩法库移入 4 MiB 范围，去掉无声设备用不到的上传音频预留，保留 NVS、留言和安全更新所需空间。应用和链接器都要支持这张新表。
2. **减少固定依赖**。无声映射还有图片 759,514 B、语录 42,930 B 与目录和对齐 798 B，另有 633,098 B 固定图集。下一步可以让每款玩法只依赖它要用的图块和字形，按容量限制运行包数量。
3. **适配内存和指令集**。现有引擎面向 S3 双核和外部 PSRAM。240 × 240 的 RGB565 双缓冲需要 230,400 B，PSRAM 充足时三帧合计 345,600 B，鱼缸另按需分配同等大小的底图缓存，还要给 Wi-Fi、图集与控制台留出运行内存。无 PSRAM 设备需要另行验证分带绘制、按需解码等方案，目标芯片、显示驱动与引脚配置也须匹配。

## 4 MiB 适配进度

两个小板目标复用 CBR1、CBP2 和 PLY3，按条带绘制同一个鱼缸。它们不加载 S3 的专用模块或整幅图集。配置与主机测试见[硬件适配](../ports/)。[3.0 估算](../docs/history/3.0小容量评估.md)仅记录当时的九玩法工程。
