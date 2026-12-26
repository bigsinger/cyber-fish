# 小智一体机 · 扬声器扩展

[使用说明](../../docs/赛博鱼缸使用说明.html#sound) · [接法与编译](../../docs/编译与烧录.md#使用预编译-zip) · [完整固件](../../../firmware/esp32-s3-local-speaker-xiaozhi-154.zip)

## 素材表

前九条录音素材均由 OpenAI Sound 为本项目生成，经裁剪、重采样、响度调整和淡入淡出处理。烟花混合了爆响与空中噼啪声。圣诞和生日各有一段原创纯音乐短曲，另有独立的生日欢呼和彩炮。没有合成口播或保存个人声线。

| 编号 | 控制台名称 | 原始构建素材 | 时长（秒） | 开启「跟随互动」时 |
| ---: | --- | --- | ---: | --- |
| 0 | 烟花绽放 | [firework.wav](firework.wav) | 3.56 | 烟花玩法互动、手动放一朵 |
| 1 | 生日欢呼和彩炮 | [party.wav](party.wav) | 2.28 | 点任意尺寸的蛋糕 |
| 2 | 鱼缸泡泡 | [bubbles.wav](bubbles.wav) | 2.13 | 喂食、钓鱼等鱼缸互动 |
| 3 | 农场咯咯鸡 | [farm.wav](farm.wav) | 1.07 | 农场互动 |
| 4 | 猫咪撒娇 | [cat.wav](cat.wav) | 1.39 | 猫屋互动 |
| 5 | 小狗问好 | [dog.wav](dog.wav) | 0.93 | 汪队互动 |
| 6 | 流星划过 | [meteor.wav](meteor.wav) | 2.335 | 星海互动 |
| 7 | Merry Christmas · 圣诞铃铛 | [christmas.wav](christmas.wav) | 6.58 | 点圣诞树 |
| 8 | 生日快乐 · 音乐盒 | [birthday.wav](birthday.wav) | 9.63 | 可手动播放或加入定时歌单 |
| 9 | 圣诞雪铃 | [实时合成](../../src/soundsynth.h) | 8.016 | 可点播、定时、设为闹铃 |
| 10 | 生日烛光 | [实时合成](../../src/soundsynth.h) | 9.136 | 可点播、定时、设为闹铃 |

控制台勾选只决定定时歌单。点「播放」会切换到所选条目。互动仅在空闲时响应，定时到点遇到播放会等到空闲。全局自动事件不触发声音。关闭总开关会停止普通播放、定时和跟随互动。每日闹钟独立工作。

## 资源与实现

- 构建时仅 `--panel xiaozhi-154 --speaker` 启用，使用 16 kHz、16 位、单声道 PCM WAV。[打包脚本](../../tools/soundpack.py)将 29.905 秒音频转为 478,480 字节 G.711 μ-law，直接编入应用。更换素材后重新构建。编号 9 和 10 留给代码铃音，11 到 30 留给上传槽位。扩展表格时需要兼容已有歌单和存档中的编号，请核对 [Clip 枚举和联动](../../src/speaker.h)。
- [驱动](../../src/speakerdriver.h)只启用 I²S 发送。首次打开总开关时创建 4 KiB 栈的任务，空闲后任务阻塞等待。播放时分块解码，左右声道输出相同，四块 DMA 合计 2 KiB。结束后卸载 I²S 驱动并释放 DMA。重启前任务栈可复用，不在堆上常驻整段 PCM。
- [播放计划](../../src/soundplan.h)与文字留言独立。启用、定时、跟随互动、顺序、间隔、音量、勾选位图保存在一个 64 位设置中。计时依赖通电时长，重启后重新计时。默认音量 25%，间隔 5 分钟，三个开关均关闭。
- 当前扬声器版应用为 2,670,592 字节，占 8,323,072 字节程序空间的 32.1%。相较于仅有九条音频的扬声器版，本轮净增加 15,136 字节。不改分区、背景包与玩法图包。外接屏接法占用部分相同引脚，不支持这个扩展。

## 上传与实时合成

[生日 WAV 示例](https://github.com/tyfvf/happy-birthday.wav)展示了按频率和时长生成采样的方法。[圣诞合成器](https://github.com/Jorgebyte/christmas-synth-c)介绍了用基音、泛音和衰减包络模拟铃声。这里独立实现整数相位合成，使用两段原创短句，未导入外部项目的曲谱、音频或源码。两种合成音随播随算，无需预先写成 WAV。音频更适合保留动物叫声、真实爆响和人声的细节。

- 手机或电脑使用 Web Audio 解码 MP3、WAV，兼容无 Web Audio 时的标准 PCM16 WAV。每条为 0.1–120 秒、最多 12 MiB 的原件。转码成 16 kHz 单声道 μ-law 后，通过与控制台相同的局域网和访问码校验提交。设备只保留转换结果。启用了访问码时上传也需通过验证。
- [闪存库](../../src/soundstore.h)复用 boxart 尾部 3 MiB。一个 4 KiB 识别页、20 个目录页及 747 个数据页，净容量 3,059,712 字节。按页回读，数据写完后提交目录，启动时校验目录与数据 CRC。拒绝覆盖未识别的区域。删除释放目录及占用额度，数据页在复用时擦除，不提供安全擦除保证。预置音频和合成音只能移除或恢复，不消耗上传额度。
- 闹钟以设备时区每天触发一次，没校时不触发。开启联网校时或在浏览器同步后可独立运行。响铃优先于普通声效。先换铃声，再删除当前闹铃所用的音频。短按功能键停止当前播放，不改变明天的闹钟。
- 按键和电池接法参考[小智同款板定义](https://github.com/78/xiaozhi-esp32/tree/main/main/boards/nologo/xingzhi-cube-1.54tft-wifi)。固件读取 GPIO0 与可选的 GPIO39、40，按下记录在设备 `/state` 的 `sound.lastKey` 和 `sound.keys` 中。供电保持引脚不参与消音。电池默认关闭，启用后按 GPIO17 的 ADC2 原始值估算，5 次中值滤波，异常状态显示未知。

## 验证记录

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
