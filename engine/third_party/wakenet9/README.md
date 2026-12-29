# 「你好小智」离线唤醒与唤醒词打断依赖

`esp-sr-1.9.5-s3.zip` 仅用于乐鑫 ESP32-S3 芯片。来源为乐鑫官方 [ESP-SR v1.9.5](https://github.com/espressif/esp-sr/tree/v1.9.5) 的[组件发行包](https://components-file.espressif.com/components/espressif/esp-sr/1.9.5/espressif__esp-sr-v1.9.5.zip)，遵循随附 [ESPRESSIF MIT](LICENSE) 及部分头文件的 [Apache 2.0](APACHE-2.0.txt) 许可。分发时须保留原授权和版权信息。

归档中的文件平铺存放。构建时使用以下内容。

- `model/wakenet_model/wn9_nihaoxiaozhi_tts/` 的 `wn9_data`、`wn9_index` 与 `_MODEL_INFO_`，模型参数原样保留。
- `lib/esp32s3/` 的 `libwakenet.a`、`libdl_lib.a`、`libc_speech_features.a` 与 `libhufzip.a`。使用 Xtensa ESP32-S3 工具链的 `objcopy --strip-debug` 去除调试信息，不改推理算法。
- `lib/esp32s3/libesp_audio_processor.a` 中用于软件回声消除（AEC）的目标文件及其库内依赖，去除调试信息后保留原有目标文件顺序。
- `src/include/model_path.h` 与 `include/esp32s3/` 中的 WakeNet 与 AEC 接口和必要头文件，清单见 [voicewake.py](../../tools/voicewake.py)。

构建工具在带喇叭小智 S3 的独立构建目录生成模型描述和只读权重。固件内的权重通过 Flash 映射访问，无需另刷模型分区。「离线唤醒」和「唤醒词打断」分别控制待机与播放回答时的检测，共用“你好小智”模型权重。其他硬件目标使用空实现。

上游完整组件以 ESP-IDF 5 为依赖。本项目在现有 Arduino ESP32 2.0.17 工具链中按需链接 WakeNet9、AEC 及其依赖，不安装完整 AFE 或文件系统组件。固定使用 v1.9.5 的接口布局。更新依赖时应整体替换匹配的头文件、库及模型，并复测模型创建、连续输入、唤醒与释放。麦克风传入 16 kHz 单声道 PCM16，每次交给模型的样本数由 `get_samp_chunksize` 查询。

## 唤醒词打断的构建约定

- 重新精简音频处理库时，以 `aec_pro_create`、`aec_process`、`aec_destroy` 为入口，按静态库中的未定义符号递归查找提供实现的成员。对库副本运行 `objcopy --strip-debug`，用 `ar dD` 删除不在依赖集内的成员，再用 `ar sD` 更新索引。保留库内同名目标文件，不能按文件名解压后覆盖。链接时 `-lesp_audio_processor` 应排在 `-ldl_lib` 和 `-lc_speech_features` 前面。
- ESP-SR 1.9.5 的 S3 库使用 `aec_pro_create(16, 1, 5)`，每路 16 kHz 单声道 PCM16，每帧 16 毫秒，即 256 个采样点。此版本通用头文件还列出了多个其他模式，但实际 S3 库中模式 2 会返回空指针。替换依赖时应在目标芯片上重新验证初始化与处理。
- AEC 的输入、播放参考和输出缓冲按 16 字节对齐。按 WakeNet9 要求的样本数拼接处理后的音频，只有命中“你好小智”才会打断对话回答。网络试听只记录本地检测结果，详见[打断流程和诊断计数](../../../docs/development/3.6智能语音.md#唤醒词打断)。
