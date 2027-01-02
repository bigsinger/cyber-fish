# 乐鑫 MultiNet 5 Q8 中文推理依赖

仅用于乐鑫产品，分发时保留[许可](LICENSE)。版本与[现有 WakeNet9](../wakenet9/)统一固定为 ESP-SR v1.9.5，来自[乐鑫官方组件](https://components-file.espressif.com/components/espressif/esp-sr/1.9.5/espressif__esp-sr-v1.9.5.zip)。命令识别权重单独发布在 [mn5q8-cn.zip](../../../packages/models/mn5q8-cn.zip)。

`esp-sr-1.9.5-mn5-s3.zip` 为构建输入，不能作为板上插件安装。包含两项。

- `include/esp32s3/esp_mn_iface.h` 原样保留。
- `lib/esp32s3/libmultinet.a` 只保留 `ctc_decoder_v2.c.obj`、`language_model_v2.c.obj`、`multinet5_quantized8.c.obj`。按此顺序用 Xtensa ESP32-S3 工具链逐个提取，运行 `objcopy --strip-debug`，再用 `ar rcsD libmultinet5.a` 合并三个目标文件。不包含其他 MultiNet 代际、英文 G2P、语音数据或运行配置文件。

[构建准备脚本](../../tools/voicewake.py)与 WakeNet 共用定点计算、特征提取、模型权重读取和麦克风相关依赖。上游通用模型选择器会引入其他代际，故用[本地 C 适配器](../../plugins/asr/mn_adapter.h)只注册中文 `mn5q8_cn`。模型分区布局、调用顺序和主机测试详见[离线语音开发说明](../../../docs/development/4.12离线语音.md)。
