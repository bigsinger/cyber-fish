# 浅湾 · ESP32-C3 4 MiB 无 PSRAM 版

[项目首页](../README.md) · [中文使用说明](使用说明.html) · [共享控制台](../esp32-s3/web/index.html) · [扩展包压缩细节](../esp32-s3/docs/development/扩展包压缩.md) · [后台测试](tests/后台测试.md)

**首版状态**　两种素材来源、两档配置均通过 ESP32-C3 交叉编译和桌面测试。还没有 C3 实机数据。所有验证都使用文件或模拟接口，未操作 S3 和 ESP8266 设备。建议先在目标 C3 上验收基础版，再试扩展版，以区分硬件和美术解码的影响。

## 选哪一版

| 配置 | 基础版 | 扩展版，包含基础包 |
| --- | --- | --- |
| 构建参数 | 默认 | `--extra` |
| 背景 | 9 张像素背景和 5 种字符场景 | 共 18 种，新增星露谷、生态草缸、深海探照和珊瑚表盘 |
| 可投放宠物 | 14 种 | 共 20 种，新增虾米、魔鬼鱼、鲨鱼、鲸鱼、小丑鱼和美人鱼 |
| 宠物画风 | 像素、星露谷和字符 | 共 6 种，另有生态草缸、深海探照和珊瑚表盘 |

两版直接共用 [S3 主程序](../esp32-s3/src/main.cpp)、养成和运动逻辑、五页控制台和浏览器 WebAssembly 渲染器。C3 专用部分集中在[板级配置](src/c3board.h)、[美术读取](src/c3art.h)、[构建入口](tools/build_c3.py)和共享代码的 `FISH_C3` 路径。用户在控制台看到当前构建支持的选项。S3 继续使用原有的多缓冲和完整美术。钓鱼在共用源码中取消过程和结果文字，保留抛竿、金色星光、挣脱和返回动画，成功与脱钩各占 50%。

两档均支持缸中 9 只、仓库 20 只、自动事件、打氧、轮换、时间、日期星期、天气和温馨提示。C3 切景直接替换背景，节省两景同时驻留的空间。扩展版的六种新增宠物在像素画风下沿用仿真图的原色。切回基础版时保留原存档的宠物，缺少的图用程序绘制代替，未提供的场景和画风在启动时分别回退到水草溪流和像素。自定义留言最多 32 条，网页单次保存含点阵限 8 KiB，超出时需分批。

## 编译结果

单位均为字节。应用大小取实际 `app-0x10000.bin` 的长度，包含网页、预览模块、背景和宠物包。PlatformIO 的 Flash 估算不包含所有镜像头和对齐填充。

| 目录 | 应用镜像 | 应用分区内剩余 | 三个镜像之和 | 静态 RAM |
| --- | ---: | ---: | ---: | ---: |
| `local-base` 本地基础 | 1,345,376 | 2,521,248 | 1,360,912 | 76,996 |
| `local-extra` 本地扩展 | 1,516,464 | 2,350,160 | 1,532,000 | 76,996 |
| `public-base` 公开基础 | 1,359,360 | 2,507,264 | 1,374,896 | 76,996 |
| `public-extra` 公开扩展 | 1,530,432 | 2,336,192 | 1,545,968 | 76,996 |

- 这次用 **应用 ≤ 2 MiB、静态 RAM ≤ 96 KiB、链接后 DRAM 末端至少 160 KiB** 作为工程目标。四版均通过。它们是为验证首版选取的预算，不能代替上电测试。
- [参考板应用加出厂资源](../esp32-s3/docs/development/参考板容量.md)为 1,296,434 B。本地基础版仍多 48,942 B，约 3.8%。两种平台、文件系统和功能不同。这里按程序与美术的总长度比较，不含引导或存档。
- PlatformIO 报告静态 RAM 为 76,996 / 327,680 B，约 23.5%。[C3 的指令和数据内存](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32c3/api-guides/memory-types.html)需要结合映射表核对。本次链接的 `dram0_0_seg` 为 321,296 B，减去指令占位 55,296 B、数据与 BSS 76,996 B、对齐和堆起始标记 12 B，得到 188,992 B，约 184.6 KiB。该数只表示这段地址空间的剩余量。启动、任务栈、无线驱动、HTTP 服务、TLS 和内存碎片都会影响可分配的堆。
- 将整帧 115,200 B 改成一块 240 × 48 的 RGB565 缓冲 23,040 B，循环使用五次，节省 92,160 B。每帧只推进一次动画和养成。截图借用每段的画面，以八行读出，并且先于访问码叠加。留言通过 Flash 映射读取。天气按需创建任务，内部堆至少 56 KiB 且最大可分配块至少 17 KiB 才尝试连接。此门槛仍需实测。
- **主要的美术开销是背景。** 旧版四张 240 × 240 背景的总像素数是九张 120 × 120 基础背景的 1.78 倍。相邻八行联合压缩后，四张图由 146,434 B 减至 94,908 B，六种宠物由 23,044 B 减至 18,693 B。含 8 B 文件头的扩展包从 169,486 B 降至 113,609 B，节省 33.0%，为本地基础美术包 82,409 B 的 1.38 倍。RGB565 和透明度逐像素相同。
- 浏览器复用同一份压缩包恢复底图和缩略图，省掉四张重复的 PNG 共 90,498 B，也不再嵌入九张单独的像素缩略图。未支持 WebAssembly 的客户端可回退到截图与 60 × 60 缩略图。程序内仅打包可用的图鉴格。扩展版比本地基础版应用增加 171,088 B，其中美术包 113,609 B、网页与图标增加 40,904 B、预览模块增加 5,465 B，余下 11,110 B 是程序和对齐等差额。

## 编译和文件

从仓库根目录进入 `esp32-c3`。示例使用 Windows PowerShell、Python 虚拟环境、PlatformIO 6.1.19、Espressif32 6.12.0、Arduino、Zig 0.13.0 和 Adafruit ST7789。需保留相邻的 `esp32-s3` 源码目录。首次编译要准备工具链和依赖。脚本只构建并校验文件，无上传、串口或设备发现步骤。

```powershell
Set-Location .\esp32-c3
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
$work = 'E:\temp\cyber-fish-c3'
python -m pip install -r ..\esp32-s3\requirements.txt
python -B tools/build_c3.py --work $work
python -B tools/build_c3.py --work $work --extra
```

以上是默认自绘公开版，不依赖参考板、私有镜像或原厂素材。持有[原版干净文件](../esp8266/README.md)和本地 `esp32-s3/web/pets2.png` 的用户可改用本地构建。它从 `esp8266/private/clean-esp8266ex` 读取已准备好的素材，不访问设备。

```powershell
python -m pip install -r ..\esp8266\requirements.txt
python -B tools/build_c3.py --work $work --local-art
python -B tools/build_c3.py --work $work --local-art --extra
```

`--prepare-only` 仅生成工作副本、FSR 和预览模块。每种版本使用单独的工作子目录。发布目录 `firmware/<版本>/` 下保留三个文件和 `SHA256SUMS`，由本地构建生成，Git 仅管理源码、公开输入和文档。基础包和扩展包在编译时组合，本版未提供运行时装卸、OTA 或独立资源分区。请勿直接烧录临时的 `.fsr`，也不要混用不同构建的文件。

| 文件或保留区 | 起点 | 内容 |
| --- | --- | --- |
| `bootloader-0x0.bin` | `0x000000` | C3 引导，12,464 B |
| `partitions-0x8000.bin` | `0x008000` | 分区表，3,072 B |
| NVS 和 PHY | `0x009000` | 设置、宠物与无线参数，保留至应用起点 |
| `app-0x10000.bin` | `0x010000` | 单应用槽，容量 0x3B0000，即 3,866,624 B |
| `fishnotes` | `0x3C0000` | 最后 256 KiB 留言区，至 0x400000 结束 |

## 接线和验证

默认目标为[乐鑫 ESP32-C3-DevKitM-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html)，4 MiB Flash、DIO、无 PSRAM，屏幕沿用 ST7789 240 × 240 八针 SPI 模块。**在具体 C3 板型确认前，此接线仅是编译配置。** SCL、SDA、RST、DC、CS 依次使用 GPIO4、5、6、7、10，BOOT 使用 GPIO9。电源、背光和初次联网详见[静态帮助](使用说明.html)。更换板型时先核对引脚、启动方式和屏幕接口。

从 C++ 开发人员终端使用以下命令复现测试。浏览器检查需要 Node.js、可用的 `playwright-core` 与 Chrome，设置环境变量 `CHROME_PATH` 指向浏览器。临时文件沿用上面的 TEMP。

```powershell
python -B tests/renderer.py --work $work --art public
python -B tests/backend.py
node tests/console.cjs "$work\public-base" "$work\public-extra"
python -B ..\esp32-s3\docs\development\checks\portable.py --public --work "$work\public-extra" --packages "$work\public-extra"
```

两种素材各验证 150 组背景与画风、774 帧、44,582,400 个像素，整帧与条带输出零差异。包含试映结束与恢复、跨段宠物、互动、组件、镜像、亮度和留言。另有[分段截图、存储和天气测试](tests/后台测试.md)。浏览器加载每版实际 HTML、WASM 和图集，在模拟 HTTP 设备上验证切景、图鉴、240 和 480 像素绘制与抛竿。共享 S3 编译与桌面回归也通过，包括 12,000 次抛竿和 60,000 帧模拟。

收到对应 C3 后，再验收冷启动、颜色方向、单机和多人预览、9 宠与复杂背景、天气握手、批量留言、断电重启和长期运行。观察 115200 波特率日志的 `fps`、`heap`、`min`、`maxblock` 和 `stack`。本版对实机帧率、无线稳定性、运行时堆和长时间功耗没有测量结论。
