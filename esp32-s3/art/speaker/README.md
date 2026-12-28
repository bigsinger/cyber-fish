# 小智一体机 · 扬声器扩展

[使用说明](../../docs/赛博鱼缸使用说明.html#sound) · [接法与编译](../../docs/编译与烧录.md#使用预编译-zip) · [完整固件](../../../firmware/esp32-s3-local-speaker-xiaozhi-154.zip)

## 闹钟与铃声

在「组件 → 闹钟」打开列表，点时间进入编辑。每条闹钟可以用不同的铃声。预置音、合成音和上传的音频都可以选，声效歌单的勾选不影响闹钟。下图是手机宽度下的控制台，使用模拟数据。

![三条闹钟各自的时间和开关](../../docs/images/alarms-list.jpg) ![编辑闹钟的重复方式、时长和铃声](../../docs/images/alarms-edit.jpg)

[查看闹钟操作说明](../../docs/赛博鱼缸使用说明.html#alarm) · [上传文件与容量](../../docs/赛博鱼缸使用说明.html#upload) · [原生 MP3 与 Lua 评估](../../docs/development/MP3与Lua评估.md)

## 素材表

前八条音频和新增的四条音效由 OpenAI Sound 为本项目生成，经过裁剪、重采样、响度调整和淡入淡出处理。圣诞铃铛沿用原创纯音乐，生日音乐盒选用历史公版谱，生日欢呼和彩炮仍可单独播放。没有合成口播或保存个人声线。

| 编号 | 控制台名称 | 原始构建素材 | 时长（秒） | 开启「跟随互动」时 |
| ---: | --- | --- | ---: | --- |
| 0 | 烟花绽放 | [firework.wav](firework.wav) | 3.56 | 烟花玩法互动、手动放一朵 |
| 1 | 生日欢呼和彩炮 | [party.wav](party.wav) | 2.28 | 点任意尺寸的蛋糕 |
| 2 | 鱼缸泡泡 | [bubbles.wav](bubbles.wav) | 2.13 | 喂食、钓鱼等鱼缸互动 |
| 3 | 农场咯咯鸡 | [farm.wav](farm.wav) | 1.07 | 农场互动 |
| 4 | 猫咪撒娇 | [cat.wav](cat.wav) | 1.39 | 萌宠猫咪互动 |
| 5 | 小狗问好 | [dog.wav](dog.wav) | 0.93 | 萌宠狗狗互动 |
| 6 | 流星划过 | [meteor.wav](meteor.wav) | 2.335 | 星海互动 |
| 7 | 圣诞铃铛 · 原创 | [christmas.wav](christmas.wav) | 6.58 | 点圣诞树 |
| 8 | 生日快乐 · 音乐盒 | [birthday.wav](birthday.wav) | 12.32 | 可手动播放或加入定时歌单 |
| 9 | 木鱼与寺钟 | [woodbell.wav](woodbell.wav) | 5.00 | 信仰之光，旧档同编号闹钟停用并保留时分 |
| 10 | 生日快乐 | [实时合成](../../src/soundsynth.h) | 14.300 | 可点播、定时、设为闹铃 |
| 31 | 草原鸟鸣 | [orchard.wav](orchard.wav) | 2.60 | 草原、鹦鹉或飞鸟点缀 |
| 32 | 铁板滋响 | [griddle.wav](griddle.wav) | 2.40 | 夜市 |
| 33 | 列车掠过 | [express.wav](express.wav) | 2.80 | 之城 · 进站和发车 |

编号 31～33 是独立的互动环境音，可从列表末尾直接试听。编号 0～10 与上传曲目可加入歌单或选作闹铃。第一次升级会移除旧歌单中退役的第 9 位，避免用户没有勾选却听到寺钟。没有保存人声，佛号可由使用者上传。

「语音声效」组内的播放器与「温馨提示」独立。声效连播和定时共用勾选的歌单。「全选」包括所有可用的声音，「全不选」结束连播并关闭定时，保留音频文件。选循环或随机后，点中间按钮开始或停止连播，点两侧按钮切换曲目。点某条右侧的播放键可单独试听。关掉网页后盒子继续连播，重启不恢复手动连播。连播期间暂停定时，停止后重新计算间隔。

互动仅在空闲时响应，定时到点遇到播放会等到空闲。全局自动事件不触发声音。关闭总开关会停止普通播放、定时和跟随互动。各条闹钟独立工作。

## 资源与实现

- 构建时仅 `--panel xiaozhi-154 --speaker` 启用，使用 16 kHz、16 位、单声道 PCM WAV。[打包脚本](../../tools/soundpack.py)保留 45.395 秒音频的全部 726,320 个原始样本，合计 1,452,640 字节 PCM16，直接编入应用。更换素材后重新构建。编号 9 用于木鱼与寺钟，10 用于合成生日曲，11 到 30 留给上传槽位。扩展表格时需要兼容已有歌单和存档中的编号，请核对 [Clip 枚举和联动](../../src/speaker.h)。
- [驱动](../../src/speakerdriver.h)只启用 I²S 发送。首次打开总开关时创建 4 KiB 栈的任务，空闲后任务阻塞等待。播放时用 43 点半带 FIR 将 16 kHz 输入插值到 32 kHz，左右声道输出相同。参考[小智音频驱动](https://github.com/78/xiaozhi-esp32/blob/main/main/audio/codecs/no_audio_codec.cc)采用每声道 32 位时隙，按 24 位精度缩放并左对齐。六块 DMA 合计 12 KiB，可缓冲 48 毫秒。启播时先送 120 毫秒数字静音，再用 32 毫秒渐入。末尾及闹钟回绕处分别淡化 8 毫秒。控制台状态中的 maxBlockUs 记录本次最长送块间隔，单位微秒。结束后卸载 I²S 驱动并释放 DMA。重启前任务栈可复用，不在堆上常驻整段 PCM。
- [播放计划](../../src/soundplan.h)与文字留言独立。启用、定时、跟随互动、顺序、间隔、音量、勾选位图保存在一个 64 位设置中。计时依赖通电时长，重启后重新计时。默认音量 25%，间隔 5 分钟，三个开关均关闭。
- 当前扬声器版应用为 5,814,512 字节，占 8,323,072 字节程序空间的 69.9%。静态内存 67,420 字节。分区、两个图包和用户声音库不变。外接屏接法占用部分相同引脚，不支持这个扩展。

## 上传与实时合成

[生日 WAV 示例](https://github.com/tyfvf/happy-birthday.wav)展示了按频率和时长生成采样的方法。[圣诞合成器](https://github.com/Jorgebyte/christmas-synth-c)介绍了用基音、泛音和衰减包络模拟铃声。本项目独立实现整数相位合成，未导入上述项目的源码、乐谱或录音。每个音符独立起音和衰减，按演奏时间交叠。开启声效或闹钟后，分批将旋律和伴奏合成为 16 位 PCM，缓存在 457,600 字节 PSRAM 中。缓存完成后与预置 WAV 使用同一读取路径。缓存未就绪或没有足够空间时仍可逐样本合成。

- **生日音乐盒 WAV**　在 S3 目录运行 `python tools/birthday_wav.py`，按下方公版谱渲染[一遍完整旋律](birthday.wav)，独立的击弦音色带有自然尾音。时长 12.32 秒，首尾采样均为零。点该行的播放键试听一遍。只勾这一条并点组内播放键即可循环。
- **《生日快乐》**　选自 [The Cable Company《Beginners Book of Songs》1912 年版的谱页](https://commons.wikimedia.org/wiki/File:Beginners_Book_Of_Songs.pdf)。两版都以该页三拍子旋律为基础，按生日歌词拆分弱起、移高八度并简化伴奏。板上合成版沿用编号 10，速度较慢，减弱了泛音。
- **个人使用的圣诞曲目**　《We Wish You a Merry Christmas》是另一首歌。按[布里斯托大学的考证](https://www.bristol.ac.uk/news/2017/december/we-wish-merry-christmas.html)，常见版本最早的记谱可能在 1935 年。本次未核实到同旋律更早的公版乐谱，发布包未收录这首歌。个人上传的音频仅保存在本机，无需提交到仓库。
- **开源项目调研**　[Arduino 播放器](https://github.com/asilichenko/arduino-play-melody)和 [ESP8266 圣诞装饰](https://github.com/andrespineli/merry-christmas)均采用 MIT 许可。项目的代码许可不能单独证明其中曲谱的来源和公版状态，本次只核对了项目说明和许可，未导入曲谱或录音。

- 手机或电脑使用 Web Audio 解码 MP3、WAV，兼容无 Web Audio 时的标准 PCM16 WAV。每条为 0.1–120 秒、最多 12 MiB 的原件。转码成 16 kHz 单声道 μ-law 后，通过与控制台相同的局域网和访问码校验提交。设备只保留转换结果。上传成功后自动勾选，不会打开已关闭的声效或定时开关。启用了访问码时上传也需通过验证。
- [闪存库](../../src/soundstore.h)复用 boxart 尾部 3 MiB。一个 4 KiB 识别页、20 个目录页及 747 个数据页，净容量 3,059,712 字节。按页回读，数据写完后提交目录，启动时校验目录与数据 CRC。拒绝覆盖未识别的区域。删除释放目录及占用额度，数据页在复用时擦除，不提供安全擦除保证。预置音频和合成音只能移除或恢复，不消耗上传额度。
- [闹钟列表](../../src/alarmplan.h)使用 8 个固定槽。每条独立开关，支持只一次、[法定工作日](../../docs/development/法定工作日.md)和每天。校时后脱离浏览器独立运行，未校时不响。所有闹钟引用的铃声都受到删除保护，包括暂时关闭的闹钟。同一时刻依槽号顺序播放，短按功能键清空本轮排队。
- `alarm-v2` 保存列表、版本、一次性目标日或上次已处理日期。提交时检查版本，拒绝另一页面过期的编辑。保留 `alarm-v1` 的电量和隐藏曲目设置，原有单闹钟按每天迁移。关闭且完全未改动的出厂配置不会占用槽位。
- 按键和电池接法参考[小智同款板定义](https://github.com/78/xiaozhi-esp32/tree/main/main/boards/nologo/xingzhi-cube-1.54tft-wifi)。固件读取 GPIO0 与可选的 GPIO39、40，按下记录在设备 `/state` 的 `sound.lastKey` 和 `sound.keys` 中。供电保持引脚不参与消音。电池默认关闭，启用后按 GPIO17 的 ADC2 原始值估算，5 次中值滤波，异常状态显示未知。

## 验证记录

- **数字输出**　[精度测试](../../docs/development/checks/speaker-driver/precision.cpp)以原始采样乘以增益为基准，对齐滤波延迟、略去首尾淡化，仅比较原始采样时刻。九条预置音频在 6% 音量下的合计数字信噪比约 87.8 dB，25% 和 100% 音量下采样值逐点相符。该数据不包含功放和扬声器。在「全局 → 扬声器音量」调低音量后，分别试听一条预置音频和一条自定义音频。详见[底噪排查](../../docs/赛博鱼缸使用说明.html#noise)。
- **合成音**　用[合成回归测试](../../docs/development/checks/speaker-driver/songs.cpp)直接调用固件的振荡器、包络和输出滤波器，校验音高、时长、起止点以及满音量下的余量。[闹钟测试](../../docs/development/checks/alarm.cpp)还会逐样本核对缓存与直接合成的结果。

- [驱动离线测试](../../docs/development/checks/speaker-driver/README.md)覆盖解码、淡入淡出、换曲和释放。[播放计划测试](../../docs/development/checks/soundplan.cpp)覆盖计时回绕、空选、非法参数、随机和顺序循环。可在 `esp32-s3` 目录用以下命令执行后者。
- [控制台测试](../../docs/development/checks/box-ui.cjs)使用模拟接口检查播放、停止、音量、定时、勾选和无扩展回退。桌面 Chromium 和模拟 iPad 视口的 WebKit 均已通过。
- 首版实机只写入应用并核对摘要。小智 1.54 一体机使用 12% 音量播放一次「猫咪撒娇」，现场确认声音正常。播放期间板端采样约 39 帧/秒，静音约 41 帧/秒。测试后总开关、定时、跟随互动均关闭。其余素材按构建结果核对，未逐条在该喇叭上试听。
- 本次实机通过浏览器上传静音 MP3，确认曲目出现在闹钟选择器并可删除。另一次跨页静音数据上传后重启，确认能读回，删除后回到 3,059,712 字节。临时开启电池检测取得稳定估值，未做电芯容量校准。
- 离线回归另见[闹钟与两种音源](../../docs/development/checks/alarm.cpp)、[闪存掉电与碎片](../../docs/development/checks/soundstore/check.cpp)、[电量曲线与图标](../../docs/development/checks/powerstatus.cpp)。闹钟测试编译时需把扬声器版构建目录的 `src` 和两套测试的 `mock` 加入头文件搜索路径。

```powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
python -m ziglang c++ -std=c++11 -nostdlib++ -Isrc docs/development/checks/soundplan.cpp -o E:\temp\soundplan.exe
if ($LASTEXITCODE -eq 0) { & E:\temp\soundplan.exe }
```
