# 浅湾 · ESP8266 4 MiB 移植版

[项目首页](../../README.md) · [中文离线使用说明](使用说明.html) · [下载固件](../../firmware/README.md) · [原厂美术归档](../../assets/README.md) · [原参考板备份](../README.md)

**首版仅通过编译和桌面模拟。** 目标为 [D1 mini / ESP8266EX](https://www.wemos.cc/en/latest/d1/d1_mini.html) 4 MiB，ST7789 240 × 240。开发时未访问串口或实物板。原参考板仍使用店家电子鱼缸 2.7，本版使用浅湾源码、独立接线和自定义存档布局。验证请另用空白板，不要覆盖参考板。

## 选版

| | 基础版 | 扩展版，已含基础包 |
| --- | --- | --- |
| 原厂美术 | [下载基础版](../../firmware/esp8266-local-base.zip) | [下载扩展版](../../firmware/esp8266-local-extra.zip) |
| 自绘美术 | [下载基础版](../../firmware/esp8266-public-base.zip) | [下载扩展版](../../firmware/esp8266-public-extra.zip) |
| 背景 | 9 张像素图 + 5 个字符场景 | 共 18 种，新增星露谷、生态草缸、深海探照、珊瑚表盘 |
| 宠物 | 14 种 | 20 种，新增虾米、魔鬼鱼、鲨鱼、鲸鱼、小丑鱼、美人鱼 |
| 画风 | 像素、星露谷、字符 | 另有生态草缸、深海探照、珊瑚表盘 |

两档均提供板载网页、家庭网络接入、访问码、实时预览、9 个缸中位置和 20 个仓库位置。互动、自动事件、打氧、时钟、日期星期和分类留言都保留。鱼竿抛出后只播放动画，钓起与挣脱各 50%。资源随应用一起编译，无需另装文件系统，也不支持在运行时插拔美术。

**屏幕信息**　时间和日期可独立启用。浅湾归档镜像的天气开关为灰色，当前共享网页已移除该控件。两档均不申请定位或查询天气。玩法与画面资源在构建时选定。小智 S3 的 [CBR1 选装包](../../packages/) 需要不同的指令集、内存和分区，不能在本机上传或刷写。

## 体积与内存

首版给应用设定 900 KiB、静态 DRAM 48 KiB、指令 RAM 32 KiB 的预算，目标是保留约 32 KiB 或更多地址空间给动态分配。以下为编译和链接结果，单位均为字节。

| 版本 | 含引导的镜像 | 1,044,464 B 预算余量 | PlatformIO 静态 RAM | 含间隙的 DRAM 用量 | DRAM 末端余量 |
| --- | ---: | ---: | ---: | ---: | ---: |
| local-base | 608,112 | 436,352 | 43,788 | 43,856 | 38,064 |
| local-extra | 778,064 | 266,400 | 46,204 | 46,272 | 35,648 |
| public-base | 622,096 | 422,368 | 43,788 | 43,856 | 38,064 |
| public-extra | 792,000 | 252,464 | 46,204 | 46,272 | 35,648 |

四版 IRAM 均为 28,381 B，保留 32 KiB 指令缓存，具体分配见 [Arduino Core MMU 说明](https://arduino-esp8266.readthedocs.io/en/3.1.2/mmu.html)。实际程序预算取 4m1m 链接脚本与 PlatformIO 的限制，统计镜像用文件长度，包含 eboot、网页、预览模块和全部美术。应用地址窗口远小于物理闪存，不可将剩余闪存直接算作程序余量。

同一硬件系列的[店家参考值](../../esp32-s3/docs/development/参考板容量.md)为应用 943,376 B、出厂文件 353,058 B，共 1,296,434 B。本版两档应用已内嵌页面和美术。功能、素材及布局有差异，这组数值只比较存储成本。

**编译预算达标，运行时尚待验证。** ESP8266 数据 RAM 总计 81,920 B。链接后 DRAM 末端余量未扣除 SDK 启动、留言簿、Wi-Fi、TCP 连接、任务运行和堆碎片。以原厂扩展版为例，35,648 B 减去 4,332 B 常驻留言簿，理论上还剩 31,316 B，再减去 6,144 B 最大留言上传约为 25,172 B。真实空闲堆还会更低。网页在接收大批量留言前检查剩余堆，空间不足时拒绝这次上传。不能据此保证多客户端稳定性或帧率。

## 复用和取舍

- [主程序](src/main.cpp)接管本芯片的初始化、单循环和 SPI 输出。三平台共用 [鱼群及事件](../../esp32-s3/src/swim.h)、[命令解析](../../esp32-s3/src/control.h)、[命令执行](../../esp32-s3/src/actions.h)、[控制页](../../esp32-s3/web/index.html)、[浏览器渲染器](../../esp32-s3/web/viewer/viewer.cpp)及养成、组件和留言逻辑。沿用 C3 资源配置和 [FSR 读取路径](../../esp32-c3/src/c3art.h)。构建时需保留三个源码目录。
- 画面分为 30 个 240 × 8 条带。3,840 B 像素缓冲与 4,084 B 的位姿、JSON 和留言编辑工作区错时共用。整帧只推进一次物理。大图表留在 IROM，按对齐规则读取。基础版读行器 361 B，扩展版 2,652 B。基础美术包 82,409 B，扩展资源增加 113,609 B，详见[压缩验证](../../esp32-s3/docs/development/扩展包压缩.md)。
- [HTTP 服务](src/http8266.h)在板内运行，页面、图集和 WASM 均从板子取得，实时动画以位姿数据驱动。浏览器不能运行 WASM 时可回退到分段截图。截图不含屏上网络地址或访问码。
- ESP8266 的 `/state` 返回 `weatherAvailable: 0`，地点及读数为空。旧版查询、设置位置和开关命令返回 HTTP 400。保留原存档结构，启动时只在内存中清除天气启用位。下次保存组件设置时才写入。旧版已由手机代查，本次移除代查后原厂两档的镜像各减少 976 B，静态 RAM 各减少 12 B。链接对齐后多出 8 B，不应把浏览器原先的内存开销计为板端节省。
- 留言最多 32 条，每条 64 字，单次上传限制为 6 KiB，含字形。目录常驻，按需从 Flash 读字形。掉电恢复及只读保护见[存档测试](tests/存档测试.md)。

## 编译与验证

在仓库根目录进入 `esp8266/portable`。已测试 PlatformIO 6.1.19、Espressif8266 4.2.1、Arduino Core 3.1.2、Xtensa GCC 10.3、Adafruit ST7789 1.11.0。首次准备工具链需要联网。构建脚本无串口和写板步骤。

```powershell
Set-Location .\esp8266\portable
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
$work = 'E:\temp\fish-8266'
python -m pip install -r ..\..\esp32-s3\requirements.txt
python -B tools/build_8266.py --work $work --local-art
python -B tools/build_8266.py --work $work --local-art --extra
```

省略 `--local-art` 使用自绘素材。`--prepare-only` 只准备工作副本、资源和网页。每版产物在 `firmware/<版本>/`，包含 `aquarium-0x000000.bin` 和 SHA256SUMS。发布包另附中文使用说明。构建时会检查两个镜像头、Flash 模式、段范围、异或校验、长度、整包 CRC 和 ELF 内存范围。

在 C++17 开发人员终端运行下列回归。浏览器测试需 Node.js、`playwright-core` 及指向本机 Chrome 的 `CHROME_PATH`。测试使用内存闪存、模拟客户端与拦截的离线请求。

```powershell
python -B tests/persist.py
python -B tests/http.py --work $work
python -B ..\..\esp32-c3\tests\renderer.py --work $work --esp8266
node tests/console.cjs "$work\local-base" "$work\local-extra"
```

原厂、自绘两种美术分别验证基础 226 帧和扩展 548 帧，共 89,164,800 像素，8 行条带与整帧参考图零差异。四种构建的 HTTP 生产代码共通过 384 个模拟请求，覆盖访问码冷却、拒绝异常长度、二进制留言、位姿、缩略图、截图、天气停用与旧配置迁移。网页测试另核对 240 和 480 分辨率渲染、切换背景和画风、抛竿、校时、天气提示及旧配置无定位和外部请求。

## 接线和地址

按 [D1 mini](https://docs.platformio.org/en/latest/boards/espressif8266/d1_mini.html) 编译，CPU 160 MHz，Flash 4 MiB DIO 40 MHz。接线为编译假设，需要在新板实测。断电后先核对丝印和屏幕供电要求。

| ST7789 | D1 mini |
| --- | --- |
| GND / VCC | GND / 3V3 |
| SCL / SDA | D5（GPIO14） / D7（GPIO13） |
| RST / DC | D0（GPIO16） / D2（GPIO4） |
| CS / BL | D1（GPIO5） / 3V3，限支持此接法的背光模块 |

软件约定可选常开按键接 GPIO0 与地。启动时保持松开。板子只有 RST 时可直接通过网页操作。热点 `CyberBox`，密码 `12345678`，访问 [直连控制台](http://192.168.4.1/)。配置家庭网络后使用屏幕上的 IP 或 [局域网域名](http://lagoon-8266.local/)。同名热点并存时请核对网页帮助中的芯片和版本。

本版程序从 `0x000000` 开始。保存区 `0x320000–0x32FFFF`，留言区 `0x330000–0x36FFFF`。它们位于 [4m1m 文件系统预留范围](https://arduino-esp8266.readthedocs.io/en/3.1.2/filesystem.html)内，不能再挂载或格式化该文件系统。本版无 OTA。旧店家系统不能直接按此布局升级，不能混用其 LittleFS 文件或恢复镜像。

后续实测应先看基础版冷启动与颜色方向，再逐项加到九宠、复杂背景、手机长时预览、多端访问、批量留言和家庭联网。以串口 115200 的 `fps10 / 10`、`heap`、`minSample`、`maxblock`、`stack` 和重启后的存档为准。`minSample` 只取帧尾采样，不能代表瞬时最低堆。
