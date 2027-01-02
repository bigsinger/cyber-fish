# 网络电台的 AAC-LC 解码器

仅用于 ESP32-S3 电台插件。解复用和 ADTS 对齐在 `engine/plugins/radio/` 中进行，`radioaac.h` 针对一帧完整的 ADTS 调用乐鑫独立 AAC 接口。MP3 仍由原有解码器处理。无声版无需链接此库。

## 用户可用范围

- 支持 8、11.025、12、16、22.05、24、32、44.1、48 kHz 的 AAC-LC，单声道或双声道，ADTS 每帧一个数据块。允许有或无 ADTS CRC 字段。本层不检查 CRC 真伪。
- 一个完整帧还原成每声道 1024 个 16 位采样。立体声使用 32 位中间值取左右平均。保持原采样率，不展开 AAC-Plus 的高频增强。电台缓冲另有限制，以插件说明为准。
- 只有收到正确格式的 AAC 帧才需要创建实例。切台、停播或卸载时由调用方执行 `end()`。同一时刻只在播放器任务中使用一个实例。

## 依赖与许可

- [乐鑫 ESP Audio Codec 2.7.0](https://components.espressif.com/components/espressif/esp_audio_codec/versions/2.7.0/readme)，上游 [esp-adf-libs，固定提交](https://github.com/espressif/esp-adf-libs/tree/d98cd582f0b7dc2b8fb187f898ad98c8dcb5f958/esp_audio_codec)，组件声明 ESP-IDF 4.4 或更高版本。本目录的预编译库专用于 ESP32-S3。
- `librecaac.a` 来自上述提交的 `lib/esp32s3/libesp_audio_codec.a`，原件 Git blob ID 为 `42cc6dfda8c86898f3c80ea17f1fd45cc6eae0b3`。保留解码入口及其依赖，移除编码器、其他格式与公共注册器。四个上游头文件集中放在 `include/`，只整理了空白。换库时头文件和 `librecaac.a` 需要一起更换。
- [LICENSE](LICENSE) 收录 Espressif Modified MIT 和 Apache-2.0。乐鑫允许该代码随乐鑫产品使用和分发，请随二进制保留许可文本。底层 AAC 解码器的版权声明见[乐鑫第三方许可清单](https://docs.espressif.com/projects/esp-adf/en/latest/COPYRIGHT.html)。上游库不用于非乐鑫目标，桌面测试只模拟接口。

## 重新提取最小链接子集

通常直接使用本目录的库即可。更新库时，在新的临时目录里执行下列 PowerShell 命令。需要把 PlatformIO 的 `toolchain-xtensa-esp32s3/bin` 加入 PATH。本次使用 crosstool-NG esp-2021r2-patch5，GCC 8.4.0，GNU ld 2.35.1。

```powershell
$ErrorActionPreference = 'Stop'
$commit = 'd98cd582f0b7dc2b8fb187f898ad98c8dcb5f958'
$url = "https://raw.githubusercontent.com/espressif/esp-adf-libs/$commit/esp_audio_codec"
curl.exe -fsSL "$url/lib/esp32s3/libesp_audio_codec.a" -o libwhole.a
if ($LASTEXITCODE -or (git hash-object --no-filters libwhole.a) -ne '42cc6dfda8c86898f3c80ea17f1fd45cc6eae0b3') { throw '上游文件不匹配' }
xtensa-esp32s3-elf-ld -r --gc-sections `
    -u esp_aac_dec_open -u esp_aac_dec_decode -u esp_aac_dec_close -u esp_aac_dec_reset `
    -o aaconly.o libwhole.a
if ($LASTEXITCODE) { throw '提取失败' }
xtensa-esp32s3-elf-objcopy --strip-debug --remove-section=.comment `
    --rename-section .iram1=.text.radioaacopt --rename-section .iram1.literal=.literal.radioaacopt `
    --keep-global-symbol esp_aac_dec_open --keep-global-symbol esp_aac_dec_close `
    --keep-global-symbol esp_aac_dec_decode --keep-global-symbol esp_aac_dec_reset `
    --redefine-sym malloc=radioaac_malloc --redefine-sym calloc=radioaac_calloc `
    --redefine-sym free=radioaac_free --strip-symbol=realloc aaconly.o radioaac.o
if ($LASTEXITCODE) { throw '整理符号失败' }
xtensa-esp32s3-elf-ar rcsD librecaac.a radioaac.o
if ($LASTEXITCODE) { throw '归档失败' }
xtensa-esp32s3-elf-nm -g librecaac.a
xtensa-esp32s3-elf-size librecaac.a
```

1. 上游库的 AAC 依赖中包含若干通用弱符号。只公开四个 AAC 入口，避免改变宿主的日志和分配器。固定版本的 `realloc` 没有有效引用。若上游更新后出现新分配入口，应先核实并处理。
2. 原先标记为 IRAM 的约 1.8 KiB 指令和字面量也随电台映射，因此只能在普通播放任务调用。构建时使用 `-Iradioaac -Lradioaac -lrecaac`，不启用整库强制链接。电台插件的链接规则需一并收集库的指令、字面量和只读数据。
3. 此工具链测得该库代码与只读数据 118,395 B，库本身 `.data`、`.bss` 均为零。封装另有 4 B 计量和 8 B 实例。库的内存申请和 4 KiB 双声道输出缓冲均指向 PSRAM。解码器主块约 35 KiB，连同其他工作块和输出缓冲共申请 54,180 B，实际运行时占用通过 `radioaac::Decoder::heapBytes()` 读取，不含网络和播放 FIFO。最终闪存占用以固件链接报告为准。

## 测试

桌面端在临时目录中执行 `cl /nologo /std:c++14 /utf-8 /W4 /WX /EHsc /O2 <本目录>\tests\decoder.cpp`，再运行生成的程序。也可以用支持 C++11 的宿主编译器。验证帧头、采样率、声道、CRC 字段、边界、声道合并、解码失败以及反复启动和释放。

`mock.h` 仅用于桌面，模拟解码器返回值，不解码节目。测试通过不代表实机上的节目声音已经验收。目标机器还需核对插件内存、首次解码、连续分片、采样率和停止回收。

### 验证目标库

在独立的 ESP32-S3 测试构建中链接 `tests/silence_s3.cpp` 和 `librecaac.a`。电台关停时调用 `radioaac_test_silence(mono, &peakBytes)`，提供 1024 个 `int16_t` 的输出空间和一个 `unsigned` 变量。返回 0 表示单、双声道各 9 种采样率、每组 8 帧共 144 帧全部静音，且每轮释放后计量归零。负值依次代表参数或占用错误、初始化失败、采样数或采样率异常、出现非零样本、计量未归零。

已在乐鑫 ESP32-S3 QEMU 模拟器中以目标库通过上述测试，替代堆记录到 7 次申请共 54,180 B。该数字不含 ESP-IDF 的内存块对齐和管理开销。另逐一模拟 7 次分配失败，均返回初始化失败并释放前面已分配的块。模拟器测试不涉及网络、节目、扬声器或真实 PSRAM 速度。
