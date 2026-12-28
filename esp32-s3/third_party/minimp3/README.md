# minimp3 解码器

带扬声器的 ESP32-S3 版本通过 [mp3stream.h](../../src/mp3stream.h) 按帧解码 MP3。该目录只包含解码器源码、许可和说明，不包含音频素材。

## 来源与许可

从 [lieff/minimp3 的固定提交](https://github.com/lieff/minimp3/tree/928adbca79502dbeb4cd6dc8194c31c36228e221) 原样引入 `minimp3.h` 和 `LICENSE`。上游采用 [CC0 1.0 Universal](LICENSE)。该许可针对解码器，用户上传的音频由其各自的权利人授权。

上游提交为 `928adbca79502dbeb4cd6dc8194c31c36228e221`。两个文件的 Git 对象均已与该提交的目录树核对。

| 文件 | SHA-256 |
| --- | --- |
| [minimp3.h](minimp3.h) | `fd0653dd2fc64a508013bf1069259a1d83dd225ebbebc2971295f1249603bd4e` |
| [LICENSE](LICENSE) | `6a1ee543e5282cd9061881edf462e6fdab181f328da71fc2c9a6950a80e94d01` |

## 编译与内存

在单个编译单元定义 `MINIMP3_IMPLEMENTATION`、`MINIMP3_ONLY_MP3`、`MINIMP3_NO_SIMD`，保留默认的 16 位有符号 PCM 输出。每次切换文件或重新开始播放时调用 `mp3dec_init`，同一首音频连续解码期间保留解码器状态。函数返回每声道的采样数，立体声 PCM 交错存放。

用 Xtensa ESP32-S3 GCC 8.4.0 单独编译头文件，在 `-O2 -fstack-usage` 下，`mp3dec_decode_frame` 自身的栈帧为 16,624 字节，尚需留出调用链和播放任务的空间。解码器状态占 6,668 字节，一帧 PCM 缓冲至多占 4,608 字节，这两块由播放模块在堆上分配。解码放在独立的播放任务中，上传接口仅校验帧结构。

这些数值来自静态编译。更换工具链或升级解码器后，应重新测量播放任务的剩余栈空间和实际送音间隔。
