# 赛博盒子开发指南

[项目首页](../../README.md) · [用户手册](../赛博鱼缸使用说明.html) · [文档索引](../README.md) · [安装与升级](../编译与烧录.md) · [引擎与容量](../../engine/README.md)

## 4.14.0 开发入口

仅使用设备时，先看[在线使用手册](https://bigsinger.github.io/cyber-fish/guide/)。下表面向准备改动代码、资源包或插件的人。文档名里的版本号表示功能首次引入或记录的阶段，具体协议和硬件要求看各文正文。

| 要做的事 | 先读哪些资料 |
| --- | --- |
| 开发独立玩法 | [玩法包规范](玩法包规范.md) · [Lua 接口](3.4Lua接口.md) · [公共资源与主题资源](统一资源引用.md) · [制作首个场景](3.0玩法开发.md) |
| 研究已有玩法 | [养花](../../themes/garden/) · [四个 Lua 玩法](3.3四个Lua玩法.md) · [关键帧和粒子示例](../../themes/lantern/) · [星图数据](星图数据.md) · [移动与朝向](动物与人物移动朝向.md) |
| 编写后台服务 | [原生插件安装、签发和计量](4.0原生插件.md) · [Lua 扩展宿主](通用插件宿主评估.md) · [可选的 Wi-Fi 信号观察示例](4.2Wi-Fi探人.md) |
| 修改语音与电台 | [ASR 与实测](4.12离线语音.md) · [TTS 插件](../../engine/plugins/tts/) · [网络电台](4.0网络电台.md) · [订阅与搜索](4.0网络电台.md#订阅目录与关键词搜索) · [中国之声 HLS 一分钟直连](4.0网络电台.md#中国之声一分钟直连) · [MP3 直连记录](4.0网络电台.md#432-直连验证) |
| 修改日历和资源 | [日期时间、闹钟与提醒](4.2日期时间.md) · [法定工作日](法定工作日.md) · [分类管理](分类管理.md) · [语录来源](毛主席语录选编.md) |
| 重测画面与资源 | [性能采样](性能采样.md) · [下方离线回归](#离线回归) · [实机复测](#实机复测) |

**查历史演变时**，可按 [3.0 独立场景](3.0实机验证.md)、[3.2 八个原生玩法](3.2独立玩法与实测.md)、[3.4 独立鱼缸](3.4独立鱼缸.md)、[3.4.1 精简背景](3.4.1壁炉与精简主题.md)、[引擎能力与演进](引擎能力与演进.md)的顺序阅读。[3.6 联网语音](3.6智能语音.md)仅供回顾，当前有声版改用离线口令控制。更早的接线、容量与性能记录见[历史索引](../history/)。

以下命令从仓库根目录运行。默认在电脑上检查和构建，最后一节单列需连接实机的测试。

## 目录与发布方式

所有硬件共用 [build_bank.py](../../engine/tools/build_bank.py)、CBR1 资源映射和玩法包格式。S3 设备使用 CBP2 目录，安装扩展插件或写入自定义分类后可升级到 CBP3 目录。硬件决定驱动、分区、内存预算和可用能力。下文的整机发行流程以 S3 为例。4 MiB 目标只维护[适配源码和桌面测试](../../ports/)。

| 目录 | 用途 |
| --- | --- |
| [themes/](../../themes/) | 九个原生玩法的策略与模块，五个 Lua 场景的源码，以及开发示例 |
| [engine/art/source/](../../engine/art/source/) | 原始美术只留一份。`plan.json`、公共包和各主题源包写入临时构建目录 `resources/` |
| [packages/themes/](../../packages/themes/) | 14 份当前运行包，可从控制台安装。九款 PLY3 原生玩法同时用于空板选装。养花、太阳系、壁炉、时钟、旋转立方体可在有声清除安装时一并选装，或启动后单独上传 |
| [packages/](../../packages/) | 选装工具从 `catalog.json` 读取 `common.zip`、`engine.zip` 或 `engine-speaker.zip`、可选 `audio.zip` 和 `themes/` 下的原生玩法。离线复制请保留此层级 |
| [完整鱼缸归档工具](../../engine/tools/fish_bundle.py) | 需要完整图集时按需生成。日常更新使用 [themes/aquarium.zip](../../packages/themes/aquarium.zip) |
| [packages/firmware/](../../packages/firmware/) | 预编译固件。空板可用 Tools 清除安装，已有设备请选保留升级。单个玩法在控制台更新 |
| [packages/plugins/](../../packages/plugins/) 与 [models/](../../packages/models/) | 原生服务与独立中文模型。首次升级有声版 4.12 要用新版 [Tools](../../tools/README.md) 迁移分区并核对插件，不能只刷应用 |
| [packages/addons/](../../packages/addons/) | 可单独安装的 Lua 扩展，和玩法、原生插件分开管理 |

发布时无需另外生成校验文件。源包清单、发行清单、ZIP 条目及模块的内部校验继续使用。保留升级时请先核对[原生插件的构建要求](4.0原生插件.md#构建和验证)。ASR、日期时间和电台需与宿主配套，TTS 遵循独立接口。旧版萌宠与信仰之光的全图包可继续使用。

### 背景精简

[打包工具](../../engine/tools/bundlepack.py)保留 [26 张原始底图](../../engine/art/worlds/)，当前官方原生运行包共带 19 张。仅 API 3 模式 3 和 8 可使用 `scenes/mask.bin`。文件为两个字节的小端整数，置位图号与实际 `.rgbz` 必须完全一致。旧包省略位图，须提供全部底图。详见[掩码和原编号约定](玩法包规范.md#稀疏背景与旧包兼容)。

- 赛博萌宠保留 0、3、5，信仰之光保留 0、2、3、4、7、8。控制台和自动换景按原图号过滤，旧选择缺图时回到第一张可用背景。
- [离线量化](../../engine/tools/compact_worlds.py)只处理保留的图片，沿用 240 × 240 RGB565 和 zlib，运行时解码方式不变。评估时分别核对保留图片的画质与删除槽位节省的空间。
- 修改选图后同时检查首装、升级、重启和回滚。玩法库按每包 4 KiB 向上取整。数据未跨入第二段时，出厂镜像只写第一段玩法数据。设备运行时仍可利用两段空间。

## 从要修改的内容开始

| 目标 | 修改入口 | 怎样交付 |
| --- | --- | --- |
| 安装现有玩法 | [官方运行包](../../packages/themes/) | 在「全局 → 玩法主题」上传单个玩法 ZIP。主菜单和轮换列表读取同一目录 |
| 复用已有渲染器制作新玩法 | [玩法包规范](玩法包规范.md)、[打包脚本](../../engine/tools/bundlepack.py) | 修改包 ID、场景、默认元素或动作时长，生成新 ZIP，用控制台安装 |
| 调整预置图片、字模或音频 | [素材目录](../../engine/art/source/README.md)、[固定资源提取](../../engine/tools/extract_resources.py) | 按 [CBR1 布局](../../engine/README.md)重建并检查引擎、固定资源和基础图集 |
| 调整画面、动作或消息格式 | [玩法状态](../../engine/src/boxgame.h)、[实屏绘制](../../engine/src/boxdraw.h)、[状态发布](../../engine/src/remote.h) | 同时验证板端和浏览器，更新嵌入网页的模块并重新构建 |
| 修改控制台 | [入口模板](../../engine/web/index.html)、[页面组装](../../engine/web/box.py)、[布置与互动](../../engine/web/box.js)、[资源管理](../../engine/web/resources.js) | 在构建目录验证最终网页。设备网页随固件发布，[在线试玩](../prototype/README.md)独立于实机 |
| 适配不同的硬件 | [4 MiB 容量预算](../../engine/README.md)、[分段解码](../history/按需解码与移植.md)、[C3 构建](../../ports/esp32-c3/README.md)、[ESP8266 移植](../../ports/esp8266/README.md) | 分别核对芯片、分区、PSRAM 和接线。运行包的大小只反映可选部分 |

## 构建与组包

仓库中的 [packages](../../packages/) 已经可以选装。安装依赖后可直接核算现成的包。默认只装无声鱼缸。`--audio` 默认选用九款玩法、扬声器引擎和 13 个原始 WAV。`--include` 的参数替换默认列表，想保留鱼缸时请写上 `aquarium`。构建依赖包括 Python、Pillow、Zopfli、PlatformIO 和 Zig，版本见 [requirements.txt](../../engine/requirements.txt)。以下 PowerShell 示例用独立的临时目录，后续代码块沿用这些变量。

~~~powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
$root = Join-Path $env:TEMP ('cyberbox-' + [guid]::NewGuid().ToString('N'))
$work = Join-Path $root 'build'
New-Item -ItemType Directory -Path $root | Out-Null
python -m pip install -r engine/requirements.txt

python -B engine/pack.py --flash 16
python -B engine/pack.py --flash 16 --audio
python -B engine/pack.py --flash 16 --include aquarium space
~~~

需要制作自己的发行目录时，使用同一提交和相同的美术参数编译两种硬件配置。下例先生成无声版，再生成扬声器版，最后将它们合并为默认无声鱼缸、可选声音和其他玩法的发行目录。只需要纯无声发行时，直接使用第一条构建命令生成的 `$silent\packages` 即可。初装目录由选包工具生成，Lua 场景 ZIP 可从[主题源码](../../themes/)分别构建。自绘版请同时省略两处 `--local-art`。

~~~powershell
$silent = Join-Path $root 'silent'
$packs = Join-Path $root 'packages'
python -B engine/tools/build_bank.py --hardware s3-xiaozhi --local-art --work $silent
python -B engine/tools/build_bank.py --hardware s3-speaker --local-art --work $work
python -B engine/pack.py --publish-pair $silent $work --out $packs
python -B engine/pack.py --packages $packs --flash 16 --include aquarium space --out "$root\first"
python -B engine/pack.py --packages $packs --flash 16 --include aquarium space --audio --out "$root\speaker-first"
~~~

| 目录 | 内容 | 使用场景 |
| --- | --- | --- |
| `$work\resources` | 源素材，公共包按图片、语录、音频和声效分类，各玩法可包含自己的图片、素材与 play.zip | 追踪资源归属，重新链接固定数据 |
| `$silent\packages` | `catalog.json`、`engine.zip`、`common.zip` 和 `themes/` 下九份原生玩法 ZIP | 纯无声版，控制台只上传玩法 ZIP |
| `$packs` | 无声版全部文件，加 `engine-speaker.zip` 和 `audio.zip`，清单记录两种布局 | 同时支持无声与有声，按参数读取文件 |
| `$silent\release`、`$work\release` | 分别为无声和有声的全装出厂 ZIP | 逐段验证，核对硬件和迁移路径后使用 |
| `$root\first`、`$root\speaker-first` | 分别为预装两款玩法的无声和有声分段 | 仅供相同布局的空板初始化。没有数据的第二段玩法库会省略 |

源素材目录与选装目录中的 `common.zip` 用途不同。前者按分类保留源文件，后者只存一份无声底座。组装有声镜像时，工具取出底座的 49 个映射项，插入 13 段 WAV，重建目录和对齐，再按目录中的记录确认重建结果。声音与底座都不能作为玩法包上传。少装玩法只减少玩法区的页数。[2.0 烧录流程](../history/2.0编译与烧录.md)仅供旧设备复查。

## 实屏、浏览器与组件

1. [主循环](../../engine/src/main.cpp)推进物理状态并提交屏幕画面。[HTTP 服务](../../engine/src/remote.h)发布状态。星海需要连线、文字、认星和流星，农场需要地块、作物和浇水信息。状态结构见 [worldwire.h](../../engine/src/worldwire.h)。
2. 普通高清鱼缸通过 `/motion` 同步位姿，[鱼群模块](../../engine/web/viewer/viewer.cpp)在浏览器绘制。需要静态点缀、节日或烟花时，[鱼缸底层](../../engine/web/fishlayer.js)先生成 240 × 240 鱼群画面，再由场景模块叠加。
3. [九玩法同步](../../engine/web/worldsync.js)从 `/world` 读取状态，由 [WebAssembly 模块](../../engine/tools/worldview.cpp)绘制中间帧。组件使用 [HUD1](../../engine/src/worldhud.h) 传当前页字形、时间、日期和电量。没有这几类信息时省略尾部。板载截图、私有图片和浏览器兼容回退使用实屏数据。
4. [温馨提示](../history/自动温馨提示.md)、[屏幕信息](../history/屏幕组件.md)、[音效与闹钟](../../engine/art/speaker/README.md)共享全局设置或资源。点缀、文案、音频的全局编辑放在「资源」，单个玩法的选择放在「互动」，屏幕信息和显示配置放在「全局」。闹钟与日程由「插件 → 日期时间」管理，只有运行中的服务才会触发提醒。[黑屏和免打扰](../history/九种玩法.md)启用时要分别检查动画暂停和闹钟行为。

修改与预览共用的 C++ 代码后，先在 `engine` 目录运行 `python tools/worldview.py --live` 更新 `web/worldlive.js`。如果影响试玩前景，也运行 `python tools/worldview.py`，再回到仓库根目录构建。只修改实机专用代码时保留原试玩产物。

### 叠加渲染的检查点

- 星海的 [星点和星图](../../engine/src/boxsky.h)要同时验证标题、淡入淡出和流星。用 [sky-pixels.py](../../engine/tests/checks/sky-pixels.py) 对照通用路径和 S3 路径的 RGB565 画面。
- 鱼缸的 [姿态与转身](../../engine/src/fishbody.h)沿用原采样。检查小鱼、金龙鱼、转弯、边缘裁剪及镜像时的效果。
- [圣诞树和蛋糕](../../engine/src/boxspans.h)按行索引可见区域。[留言测试](../../engine/tests/checks/noteart-fast.cpp)覆盖整行混色、裁剪和字形阴影。对比画质时还要测试透明处、文字滑入和滑出。
- [场景点缀](../../engine/src/worlddraw.h)编号 30、31 保留给上传图片，32～39 是飞鸟、蝴蝶和蜂群，40～43 是层云海、夕照云霞、棉花云群和紫暮云带。控制台和试玩共用[分类与图标](../prototype/icons.js)。检查 42 款预设和 2 张上传图，覆盖第 9 件摆放、第 10 件拒绝、跨玩法切换及编号 43 的隐藏和恢复，参见[玩法包规范](玩法包规范.md)。

## 离线回归

页面、玩法及固定资源的回归命令见下方。插件另见 [ASR 测试与指标](4.12离线语音.md)、[原生插件验证](4.0原生插件.md#构建和验证)、[日期时间](4.2日期时间.md)和[分类管理回归](分类管理.md#离线回归)。

使用 MSVC x64 开发人员命令行或 GCC 终端。下方命令沿用构建示例中的 `$work`，网页回归需要其中已生成的 `web/index.html`。浏览器测试需 Node.js、playwright-core、Chromium 和 WebKit，Chromium 路径用 `CHROME_PATH` 指定。下列测试只用生成文件、模拟网页和本机运行时。

~~~powershell
$checks = 'engine/tests/checks'
python -B engine/tests/test_scene_pack.py
python -B engine/tests/scene_host.py
python -B engine/tests/scene_pixels.py
node engine/tests/web_scene_live.cjs
python -B engine/tests/test_portable_bank.py
python -B engine/tests/portableplay.py
node engine/tests/web_scene.cjs "$work"
node engine/tests/web_scene.cjs "$work" --live
python -B engine/tests/test_resourcebank.py
python -B engine/tests/test_compact_worlds.py
python -B engine/tests/test_packages.py
python -B "$checks/run.py" --root $work
python -B "$checks/sky-pixels.py"
python -B "$checks/resource_content.py" --prepared $work
python -B "$checks/bundles.py"
python -B "$checks/sparse_bundles.py"
python -B "$checks/bundles.py" --prepared $work
python -B "$checks/sparse_bundles.py" --prepared $work
node "$checks/farm-sky-live.cjs"
node "$checks/fire-live.cjs"
node "$checks/box-ui.cjs" $work --bundles --bank
node "$checks/box-ui.cjs" $work --bundles --bank --ipad
~~~

`test_compact_worlds.py` 检查原始图号、稀疏包校验、RGB 峰值信噪比和亮度结构相似性。`bundles.py` 与 `sparse_bundles.py` 默认验证旧版全图模板，加 `--prepared` 后验证当前构建的玩法、缺图、跨段写入、更新与回滚。

`test_packages.py` 默认比对仓库中的出厂包，覆盖缺失可选包、文件损坏、硬件不符及闪存容量不足。要验证本次构建的两种配置，用下面的命令逐字节比较两种配置在全选九个玩法时的出厂 BIN。当前精简版只有七段，旧版全图方案可能有八段。环境变量只在当前 PowerShell 会话中生效。

~~~powershell
$env:CYBERBOX_TEST_PACKAGES = $packs
$env:CYBERBOX_SILENT_ZIP = "$silent\release\esp32-s3-bank-xiaozhi.zip"
$env:CYBERBOX_SPEAKER_ZIP = "$work\release\esp32-s3-bank-speaker.zip"
$env:CYBERBOX_BANK_RESOURCES = "$work\resources"
python -B engine/tests/test_packages.py -v
python -B "$checks/bank_delivery.py"
~~~

`bank_delivery.py` 从十个源包重建固定资源、图集和初装玩法库，逐段核对扬声器套件及发行清单。检查仓库内的发行物时，请在未设置这些测试变量的新终端中运行，避免混用两次构建。

## 实机复测

只连接目标盒子的控制台，关闭其他预览与串口监视器。先检查同一台板的地址和 USB 串口，保留完整备份。普通升级不要覆盖 NVS、留言、用户音频或玩法库。以下命令会临时切换玩法，结束后尝试切回原玩法。实机测试会重置自动轮换计时，不会刷写固件。

~~~powershell
$address = Read-Host '盒子控制台 IPv4 地址，如 192.168.4.1'
$port = Read-Host '同一台盒子的原生 USB 串口'
python -B "$checks/s3-benchmark.py" --url "http://$address/" --port $port --modes 5,0 --out "$root\plain"
~~~

测叠加时先记下原设置，在「全局 → 屏幕信息」打开时间，分别给星海、鱼缸选择相同的点缀和提示，再用新的输出前缀重测。测试后还原所有选择。自动事件、温馨提示实际出现的时段、Wi-Fi 质量和浏览器刷新率会影响结果。

- 实屏从 `-usb.txt` 中取稳定时段的串口帧率。丢弃横跨切换过程的首段，明确是否开启预览。
- 网页从 JSON 中看 `web` 和 `gaps`。前者按相邻画面去重，后者列出中位数、P95 和最长间隔。`requests` 可以区分位姿、玩法状态与实屏传输。网页帧数包含浏览器插值，传输次数和屏幕刷新率另计。
- 每轮检查 `sram`、`psram` 的当前空闲、最低空闲和最大连续块。比较时保留同样的玩法背景、画风、元素组合、自动事件、亮度与组件。

[星海和鱼缸叠加实测](../history/星海鱼缸叠加优化.md) · [九玩法与组件基线](../history/农场星海与组件实测.md) · [烟花与鱼缸预览](../history/烟花与鱼缸预览实测.md) · [首次拆包](../history/CBR1实机对比.md) · [早期开发记录](../history/开发记录.md)
