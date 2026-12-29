# 小智 S3 · CBR1 开发版

[下载开发版 ZIP](esp32-s3-bank-speaker.zip) · [SHA-256](esp32-s3-bank-speaker.zip.sha256) · [资源包](../../bundles/universal/esp32-s3/) · [分区与迁移说明](../../engine/README.md)

**[小智无声单鱼缸 ZIP](esp32-s3-bank-aquarium.zip)** · [SHA-256](esp32-s3-bank-aquarium.zip.sha256)　仅用于 16 MiB 闪存、8 MiB PSRAM 的小智 S3 一体屏空板。七段合计 2,988,420 B，只有鱼缸一个已安装玩法，没有扬声器服务与预置音频。已完成编译、分段和玩法目录验证，未刷实机。不能刷入 4 MiB 板。

上方有声开发版 ZIP 预装全部九个玩法。使用[统一选包目录](../../packages/)时默认只装无声鱼缸。空白小智一体屏没有喇叭可直接选用 `engine.zip`、`common.zip` 和 `aquarium.zip`，需要声音请选 `engine-speaker.zip`、`common.zip` 和 `audio.zip` 并加 `--audio`。有声选装默认预装全部九个玩法。两种配置共用清单与玩法 ZIP，也可用 `--include` 指定所需玩法。[星海与鱼缸叠加复测](../../esp32-s3/docs/development/星海鱼缸叠加优化.md)

有声完整 ZIP 仅面向 ESP32-S3 N16R8、1.54 英寸小智一体屏、带喇叭的接法。布局号 `88b6bf4e`。已在这款一体机上完成[数据保留与九玩法对照测试](../../esp32-s3/docs/development/CBR1实机对比.md)。新版应用为 1,591,248 B，已在小智扬声器版上验证。全部预装时共写入 6,435,460 B。日常使用可继续选择[稳定版](../README.md)。

解压后先看“先读我.html”。本包使用新分区表，不能只刷应用。八个 BIN 是空板初装用的完整集合。已有设备请先备份，避免重写两段出厂玩法库、擦除全片或跨空洞合并写入。不要刷到普通外接屏、C3 或 8266。
