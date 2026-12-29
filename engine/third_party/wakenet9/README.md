# 「你好小智」离线唤醒依赖

`esp-sr-1.9.5-s3.zip` 仅用于乐鑫 ESP32-S3 芯片。来源为乐鑫官方 [ESP-SR v1.9.5](https://github.com/espressif/esp-sr/tree/v1.9.5) 的[组件发行包](https://components-file.espressif.com/components/espressif/esp-sr/1.9.5/espressif__esp-sr-v1.9.5.zip)，遵循随附 [ESPRESSIF MIT](LICENSE) 及部分头文件的 [Apache 2.0](APACHE-2.0.txt) 许可。分发时须保留原授权和版权信息。

归档只保留以下内容，文件均平铺存放。

- `model/wakenet_model/wn9_nihaoxiaozhi_tts/` 的 `wn9_data`、`wn9_index` 与 `_MODEL_INFO_`，模型参数原样保留。
- `lib/esp32s3/` 的 `libwakenet.a`、`libdl_lib.a`、`libc_speech_features.a` 与 `libhufzip.a`。使用 Xtensa ESP32-S3 工具链的 `objcopy --strip-debug` 去除调试信息，不改推理算法。
- `src/include/model_path.h` 与 `include/esp32s3/` 中的 WakeNet 接口和必要头文件，清单见 [voicewake.py](../../tools/voicewake.py)。

构建工具在带喇叭小智 S3 的独立构建目录生成模型描述和只读权重。固件内的权重通过 Flash 映射访问，无需另刷模型分区。唤醒功能关闭时，推理模型和拼帧缓存不占运行堆。其他硬件目标使用空实现。

上游完整组件以 ESP-IDF 5 为依赖。本项目在现有 Arduino ESP32 2.0.17 工具链中仅链接独立的定点 WakeNet9 推理器及其依赖，不安装完整 AFE 或文件系统组件。固定使用 v1.9.5 的接口布局。更新依赖时应整体替换匹配的头文件、库及模型，并复测模型创建、连续输入、唤醒与释放。麦克风传入 16 kHz 单声道 PCM16，每次交给模型的样本数由 `get_samp_chunksize` 查询。
