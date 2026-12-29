# 赛博盒子与浅湾固件下载

[3.4 独立鱼缸、迁移和性能](../engine/docs/development/3.4独立鱼缸.md) · [Lua 接口与示例](../engine/docs/development/3.4Lua接口.md) · [四个新增场景](../engine/docs/development/3.3四个Lua玩法.md)

[项目首页](../README.md) · [美术来源](../assets/README.md) · [发布包 SHA-256](SHA256SUMS)

下方 2.0 稳定版沿用原有 BIN。3.2 模块版同时升级了应用和八个玩法，首次迁移见[旧机保留数据](../engine/docs/development/3.2独立玩法与实测.md)。旧版 ZIP 请用下载时同一版本的清单核对。

**[小智 S3 赛博盒子 3.4](engine/)** 可上传[养花 ZIP](../packages/v3/garden.zip)，需要 16 MiB 闪存和 8 MiB PSRAM。下方 2.0 稳定版不具备 SCN3 接口。

先看芯片型号，再选玩法。每个 ZIP 含一份可单独安装的固件、中文使用说明和校验清单。S3 2.0 的小智扬声器版已完成[实机验证](../engine/docs/development/资源与帧率.md)。另两个 S3 版本已编译并校验发布包。C3 尚待上板测试。

**通用资源版**　[小智 S3 完整发行包](engine/README.md)使用独立的 CBR1 分区表与校验清单。[统一选包目录](../packages/)默认只装无声鱼缸，`--include` 可指定其他玩法。需要闹钟与音频播放的兼容小智机型可用 `--audio` 选装扬声器引擎和音频包，有声配置默认预装九个玩法。已有设备直接在「全局 → 玩法主题」添加所需的玩法 ZIP。参见[同机迁移](../engine/docs/development/CBR1实机对比.md)与[星海、鱼缸复测](../engine/docs/development/星海鱼缸叠加优化.md)。

**下表、根目录的校验清单和常规升级步骤均针对归档稳定版。** 使用当前源码自行编译时，请以构建输出为准，预览和校时能力已更新。

## 赛博盒子怎么选

| 版本 | 玩法 | 声音与天气 | 应用分区余量 |
| --- | --- | --- | ---: |
| [C3 六玩法基础包](esp32-c3-local-box-base.zip) | 鱼缸、烟花、农场、草原、星海、夜市 | 均无 | 1,550,160 B |
| [C3 九玩法扩展包](esp32-c3-local-box-extra.zip) | 六项全部保留，增加萌宠、之城、信仰之光 | 均无 | 292,960 B |
| S3 2.0 九玩法完整版 | 可管理 ZIP、完整星图、全局点缀与节日背景 | 支持天气，声音需扬声器版 | 约 4.2–5.6 MiB |

**4 MiB、无 PSRAM 的 C3 可直接选上方任一包。** 九玩法版包含基础内容，只刷一个包。C3 采用分段渲染，星海有 24 组星图。两款的鱼缸均配 14 种宠物、14 种背景、3 种画风。如只需单鱼缸，可选下方的浅湾系列。[C3 在线说明](https://bigsinger.github.io/cyber-fish/c3/) · [容量和测试](../ports/esp32-c3/README.md)

## 全部下载

| 芯片 | 版本 | 应用字节 | ZIP 下载 |
| --- | --- | ---: | --- |
| ESP32-S3 N16R8 | 赛博盒子 · 八针外接屏 · 原厂美术 | 2,447,712 | [esp32-s3-local.zip](esp32-s3-local.zip) |
| ESP32-S3 N16R8 | 赛博盒子 · 小智 1.54 一体屏 · 分光镜整屏校正与增亮 · 原厂美术 | 2,448,512 | [esp32-s3-local-xiaozhi-154.zip](esp32-s3-local-xiaozhi-154.zip) |
| ESP32-S3 N16R8 | 赛博盒子 · 小智 1.54 一体屏 · 分光镜校正与增亮 · 扬声器扩展 · 原厂美术 | 3,968,480 | [esp32-s3-local-speaker-xiaozhi-154.zip](esp32-s3-local-speaker-xiaozhi-154.zip) |
| ESP8266 4 MiB | 原厂美术 · 基础 | 608,112 | [esp8266-local-base.zip](esp8266-local-base.zip) |
| ESP8266 4 MiB | 原厂美术 · 扩展 | 778,064 | [esp8266-local-extra.zip](esp8266-local-extra.zip) |
| ESP8266 4 MiB | 自绘美术 · 基础 | 622,096 | [esp8266-public-base.zip](esp8266-public-base.zip) |
| ESP8266 4 MiB | 自绘美术 · 扩展 | 792,000 | [esp8266-public-extra.zip](esp8266-public-extra.zip) |
| ESP32-C3 4 MiB | 赛博盒子 · 六玩法基础版 | 2,316,464 | [esp32-c3-local-box-base.zip](esp32-c3-local-box-base.zip) |
| ESP32-C3 4 MiB | 赛博盒子 · 九玩法扩展版 | 3,573,664 | [esp32-c3-local-box-extra.zip](esp32-c3-local-box-extra.zip) |
| ESP32-C3 4 MiB | 浅湾单鱼缸 · 基础版 | 1,132,240 | [esp32-c3-local-base.zip](esp32-c3-local-base.zip) |
| ESP32-C3 4 MiB | 浅湾单鱼缸 · 扩展版 | 1,521,536 | [esp32-c3-local-extra.zip](esp32-c3-local-extra.zip) |

`local` 表示使用归档原厂素材，`public` 表示自绘版。C3 文件名中带 `box` 的为多玩法，另两款沿用浅湾。`extra` 已包含基础包。S3 应用字节数不含独立的 319,844 B 鱼缸主题包、628,247 B 多玩法美术包和 2.0 两段出厂主题镜像。此处没有店家原固件和用户的设备快照。

**S3 的 [单个玩法 ZIP](../packages/) 可以直接上传到 2.0 控制台的「全局 → 玩法主题」。** 本页提供的整机固件 ZIP 用于烧录。九个初始玩法已随整机固件提供，不用再逐个上传。主题区剩余 1,208,320 B，和音频区独立。

**三款 S3 固件共用玩法和美术包。** 请按[引脚表](../engine/docs/编译与烧录.md#使用预编译-zip)选择外接屏或一体屏版本。两台都用默认热点时，先让另一台断电再配网。两台加入家庭网络后，可分别用各自的局域网 IP 打开控制台。

**语音声效**　上表中仅 `speaker-xiaozhi-154` 包含[十三条 PCM16 音频和一首合成曲](../engine/art/speaker/README.md)，在「资源」上传 MP3 或 WAV，可选原生 MP3 或兼容转码。到「互动」勾选歌单、设置定时，回「资源」删除文件释放空间。支持 8 条独立闹钟和电量估算。首响后未主动停止，会在 10、20 分钟时重响。新建默认法定工作日，可改为只一次或每天。适用于 BCLK 15、WS 16、数据输出 7 的小智一体屏。默认关闭，实机已验证素材上传、重启保留及删除。升级请保留 boxart 尾部的 3 MiB 用户声音区，发布包中没有个人上传的音频。若要退回不支持原生 MP3 的旧版，请先保留音频原件，更换相关闹铃并删除所有「原生 MP3」条目，否则旧版会拒绝挂载音频库。参见[操作说明](https://bigsinger.github.io/cyber-fish/guide/#sound)。

**屏幕信息**　从当前源码构建时，控制台提供时间和日期星期，有电量采样的配置还可显示电池。联网天气和定位已从引擎移除。上表中天气能力对应历史预编译镜像，详见[兼容说明](../engine/docs/development/屏幕组件.md)。

## 下载与校验

1. 按芯片选择一个 ZIP。GitHub 文件页显示二进制文件时，点右上角的下载按钮保存原始文件。浅湾单鱼缸系列的 `base` 有 14 个背景、14 种宠物和 3 种画风，`extra` 有 18 个背景、20 种宠物和 6 种画风。选扩展版时只要下载这一个文件。
2. 下载与 ZIP **同一次提交**的 [SHA256SUMS](SHA256SUMS)。下例在下载目录执行，以 S3 为例。把输出的 SHA-256 与清单中同名文件的一行比对，忽略大小写。如果不一致，请重新下载和核对版本。
3. 解压后保留包内清单，在解压目录核对每个镜像和离线帮助。出现任何错误时先暂停烧录。两层清单分别对应整个压缩包和里面的文件，核对时请使用对应清单。

~~~powershell
Get-FileHash -LiteralPath '.\esp32-s3-local.zip' -Algorithm SHA256
Get-Content -LiteralPath '.\SHA256SUMS' | Select-String '  esp32-s3-local\.zip$'
~~~

在**解压目录**打开 PowerShell，运行下列命令。包内文件名含中文，读取清单要使用 UTF-8。

~~~powershell
Get-Content -LiteralPath '.\SHA256SUMS' -Encoding UTF8 | ForEach-Object {
    $expected, $name = $_ -split '  ', 2
    if ($expected -notmatch '^[0-9a-f]{64}$' -or $name -notmatch '^[^\\/:]+$') { throw '清单格式错误' }
    $actual = (Get-FileHash -LiteralPath $name -Algorithm SHA256 -ErrorAction Stop).Hash
    if ($actual -ne $expected) { throw "校验失败 $name" }
    Write-Output "通过 $name"
}
~~~

## 选择安装方式

先核对板型、闪存、屏幕和引脚。文件名中的十六进制数是镜像写入起点。每个包只适用于对应芯片和存储布局，ESP8266 移植包不能恢复店家系统。已有设备请先保留完整备份。

**首次安装 2.0 与从 1.x 迁移**　请使用[完整指南](../engine/docs/编译与烧录.md)，核对分区与美术数据，写入随本版提供的 `bundles-a-0x860000.bin` 和 `bundles-b-0xba0000.bin`。写入长度以文件为准。重复写入这两段会将自定义玩法目录恢复为出厂九包。**已安装 2.0 后日常升级请保留这两段**，单个主题通过控制台更新。用户音频、留言及 NVS 均不在这两段内。

**旧声音设置兼容**　扬声器版内置单遍生日音乐盒 WAV 和独立的生日合成曲。原编号 9 已停用。使用该编号的旧闹钟会关闭，保留时间与时长，请重新选择铃声并启用。

**共用美术**　从旧图包迁移到 2.0 时，还需要核对同一 ZIP 的应用（0x10000）和多玩法图包（0xB00000）。只写入图包的实际长度，保留 0xD00000 起的用户声音。鱼缸底图包 `themes-0x800000.bin` 校验相同时可保留。

**S3 下载后从[烧录指南](../engine/docs/编译与烧录.md)的「使用预编译 ZIP」开始。** 已安装 2.0 且分区和素材一致时只需写入应用。分区迁移、资源更新、空白板首次写入各有独立步骤。命令要使用解压后的文件名，例如应用为 `app-0x010000.bin`。

| 目标板 | 压缩包内的镜像 |
| --- | --- |
| [ESP8266 D1 mini](../ports/esp8266/README.md) | 单文件，含引导、程序、网页与资源，起点 0。使用独立存档，和店家系统布局不同。 |
| [ESP32-C3](../ports/esp32-c3/README.md) | 引导 0、分区表 0x8000、应用 0x10000。 |
| [ESP32-S3](../engine/docs/编译与烧录.md) | 引导 0、分区表 0x8000、应用 0x10000、主题 0x800000、玩法 A 0x860000、多玩法美术 0xB00000、玩法 B 0xBA0000。从旧 1.94 MiB 应用槽迁移时，备份后更新分区表与应用。新槽为 7.94 MiB，旧文件区已并入。相同新布局可保留分区表。 |

## 第一次连接

新版 S3 和 C3 固件通电后连接热点 `CyberBox`，密码 `12345678`，打开 [http://192.168.4.1/](http://192.168.4.1/)。建议在「设置」启用访问码。每个 ZIP 内的 `使用说明.html` 均可独立离线阅读。以前打包的低配固件可能仍使用旧热点名，请以 ZIP 内说明为准。S3 帮助还包含配网二维码、店家接线图和实机样片。这些说明图片不会写入开发板。

## 如何重新打包

在仓库根目录运行，`--work` 指向各自已完成完整编译的工作目录。脚本限定输入文件名、核对工作目录标记和镜像校验，再把说明、清单和固件打包。它不扫描设备或备份目录。

```powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
python -B firmware/package.py esp8266 --work E:\temp\fish-8266
python -B firmware/package.py esp8266 --art public --work E:\temp\fish-8266
python -B firmware/package.py esp32-c3 --work E:\temp\cyber-fish-c3
python -B firmware/package.py esp32-c3 --box --work E:\temp\cyber-fish-c3
python -B firmware/package.py esp32-s3 --work E:\temp\cyber-fish-s3\local
python -B firmware/package.py esp32-s3 --work E:\temp\cyber-fish-s3\xiaozhi-154
python -B firmware/package.py esp32-s3 --work E:\temp\cyber-fish-s3\speaker-xiaozhi-154
```

ESP8266、C3 需要同时准备同一素材的基础版和扩展版。S3 传入单个工作目录。构建时间、路径和依赖版本可能影响二进制摘要，请使用与所选压缩包同时提交的清单。
