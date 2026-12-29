# ESP32-S3 本地中文播报依赖

`xiaole-s3.zip` 是[乐鑫 ESP-SR 1.9.5](https://components.espressif.com/components/espressif/esp-sr/versions/1.9.5) 的中文 TTS 子集，仅用于乐鑫产品。上游[授权文件](https://github.com/espressif/esp-sr/blob/v1.9.5/LICENSE)允许在乐鑫产品上使用、修改和分发。保留归档中的 `LICENSE` 和 `APACHE-2.0.txt`，分发时附上版权和许可声明。此依赖使用官方小乐合成库，未采集、训练或克隆任何个人声音。

## 适用范围

仅针对带语音功能的 ESP32-S3。使用厂商的中文解析器和音节拼接，向宿主流式输出 16 kHz、单声道、16 位 PCM。中文多音字、数字和标点使用厂商的读法，无法保证人名或罕见字发音准确。英文、表情及其他语言不保证朗读。低码率处理会损失部分音质。

[构建脚本](../../tools/voicetts.py) 在独立构建目录检查索引和每个音节的帧长，使用汇编 `.incbin` 把数据放在应用的只读映射区，无需修改分区表或覆盖用户数据。[播放适配](../../src/voicetts.h) 承接同一语音任务内的创建、分块读取和释放。

## 归档来源和处理步骤

从[官方组件 ZIP](https://components-file.espressif.com/components/espressif/esp-sr/1.9.5/espressif__esp-sr-v1.9.5.zip) 的 `esp-tts/esp_tts_chinese/` 提取以下文件。开发时处理一次，正常构建无需下载原始包或安装 FFmpeg。

- 保留 `include/` 下原版 `esp_tts.h`、`esp_tts_voice.h`、`esp_tts_voice_xiaole.h`。
- 对 `esp32s3/libesp_tts_chinese.a` 使用 Xtensa ESP32-S3 工具链的 `objcopy --strip-debug`。从 `esp32s3/libvoice_set_xiaole.a` 只取 `esp_tts_voice_xiaole.c.obj`，去掉调试信息，将其音节指针表从 `.data.xiaole_sylls` 改到只读的 `.rodata.xiaole_sylls`，再用 `ar rcs` 归档为 `libxiaole.a`。该表有 6,856 字节，不占常驻内部数据区。
- 将原版 `esp_tts_voice_data_xiaole.dat` 按 1,750 个小端偏移量分成 1,749 个独立音节。第一个偏移量位于第 40 字节，音节起始基址为 171,640。每段用 FFmpeg 的 `libopencore_amrwb` 独立解码，末尾补 320 个零样本避免截尾，再用 `libvo_amrwbenc` 按 8.85 kbps、单声道、16 kHz 转存为 AMR-WB。每段保留 9 字节文件头，后续帧均为 24 字节。
- 按原顺序拼接并回填音节偏移量。起始文件头和词典保持原样，生成的 `xiaole-8850.dat` 共 1,312,069 字节。归档不包含 FFmpeg、转码器、录音样本或其他音库。

上游参考见 [ESP-SR 中文语音合成说明](https://github.com/espressif/esp-sr/blob/v1.9.5/docs/zh_CN/speech_synthesis/readme.rst)。
