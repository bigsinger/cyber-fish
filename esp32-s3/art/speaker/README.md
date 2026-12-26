# 小智一体机 · 扬声器扩展

[使用说明](../../docs/赛博鱼缸使用说明.html#sound) · [接法与编译](../../docs/编译与烧录.md#使用预编译-zip) · [完整固件](../../../firmware/esp32-s3-local-speaker-xiaozhi-154.zip)

## 素材表

九条素材均由 OpenAI Sound 为本项目生成，经裁剪、重采样、响度调整和淡入淡出处理。烟花混合了爆响与空中噼啪声。圣诞和生日各有一段原创纯音乐短曲，另有独立的生日欢呼和彩炮。没有合成口播或保存个人声线。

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

控制台勾选只决定定时歌单。点「播放」会切换到所选条目。互动仅在空闲时响应，定时到点遇到播放会等到空闲。全局自动事件不触发声音。总开关关闭后停止播放，并关闭定时与跟随互动。

## 资源与实现

- 构建时仅 `--panel xiaozhi-154 --speaker` 启用，使用 16 kHz、16 位、单声道 PCM WAV。[打包脚本](../../tools/soundpack.py)将 29.905 秒音频转为 478,480 字节 G.711 μ-law，直接编入应用。更换素材后重新构建。增加条目请在表尾追加，保持已有编号及定时歌单的位序，同时核对 [Clip 枚举和联动](../../src/speaker.h)。
- [驱动](../../src/speakerdriver.h)只启用 I²S 发送。首次打开总开关时创建 4 KiB 栈的任务，空闲后任务阻塞等待。播放时分块解码，左右声道输出相同，四块 DMA 合计 2 KiB。结束后卸载 I²S 驱动并释放 DMA。重启前任务栈可复用，不在堆上常驻整段 PCM。
- [播放计划](../../src/soundplan.h)与文字留言独立。启用、定时、跟随互动、顺序、间隔、音量、勾选位图保存在一个 64 位设置中。计时依赖通电时长，重启后重新计时。默认音量 25%，间隔 5 分钟，三个开关均关闭。
- 本次小智原厂美术版的应用为 2,655,456 字节，占 8,323,072 字节应用分区的 31.9%，比无声版增加 499,328 字节。不改分区、背景包与玩法图包。外接屏接法占用部分相同引脚，不支持这个扩展。

## 验证记录

- [驱动离线测试](../../docs/development/checks/speaker-driver/README.md)覆盖解码、淡入淡出、换曲和释放。[播放计划测试](../../docs/development/checks/soundplan.cpp)覆盖计时回绕、空选、非法参数、随机和顺序循环。可在 `esp32-s3` 目录用以下命令执行后者。
- [控制台测试](../../docs/development/checks/box-ui.cjs)使用模拟接口检查播放、停止、音量、定时、勾选和无扩展回退。桌面 Chromium 和模拟 iPad 视口的 WebKit 均已通过。
- 实机只写入应用并核对摘要。小智 1.54 一体机使用 12% 音量播放一次「猫咪撒娇」，现场确认声音正常。播放期间板端采样约 39 帧/秒，静音约 41 帧/秒。测试后总开关、定时、跟随互动均关闭。其余素材按构建结果核对，未逐条在该喇叭上试听。

```powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
python -m ziglang c++ -std=c++11 -nostdlib++ -Isrc docs/development/checks/soundplan.cpp -o E:\temp\soundplan.exe
if ($LASTEXITCODE -eq 0) { & E:\temp\soundplan.exe }
```
