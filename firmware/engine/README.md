# 小智 S3 · 赛博盒子 3.4.1

[3.4 独立鱼缸、迁移和性能](../../engine/docs/development/3.4独立鱼缸.md) · [Lua 接口与示例](../../engine/docs/development/3.4Lua接口.md) · [四个新增场景](../../engine/docs/development/3.3四个Lua玩法.md)

[3.4.1 新版说明与实测](../../engine/docs/development/3.4.1壁炉与精简主题.md) · [安装独立主题](../../packages/themes/)

支持 [独立鱼缸](../../packages/themes/aquarium.zip)、[四个新场景](../../packages/themes/)、[赛博养花](../../packages/themes/garden.zip)、自定义场景和 3.2 签名模块包。烧录后在网页的「全局 → 玩法主题」添加养花 ZIP，出厂镜像不占用自定义槽位。两个出厂包内均含 Lua 许可。[安装、回滚与保留数据验证](../../engine/docs/development/3.0实机验证.md)

[下载开发版 ZIP](esp32-s3-bank-speaker.zip) · [资源包](../../assets/bundles/) · [分区与迁移说明](../../engine/README.md)

**[小智无声单鱼缸 ZIP](esp32-s3-bank-aquarium.zip)**　仅用于 16 MiB 闪存、8 MiB PSRAM 的小智 S3 一体屏空板。七段合计 2,937,700 B，只有鱼缸一个已安装玩法，没有扬声器服务与预置音频。已完成编译、分段和玩法目录验证，未刷实机。不能刷入 4 MiB 板。

上方有声开发版 ZIP 预装九个原生玩法。使用[统一选包目录](../../packages/)时默认只装无声鱼缸。空白小智一体屏没有喇叭可直接选用 `engine.zip`、`common.zip` 和 `aquarium.zip`，需要声音请选 `engine-speaker.zip`、`common.zip` 和 `audio.zip` 并加 `--audio`。有声选装默认预装全部九个玩法。两种配置共用清单与玩法 ZIP，也可用 `--include` 指定所需玩法。[星海与鱼缸叠加复测](../../engine/docs/development/星海鱼缸叠加优化.md)

有声完整 ZIP 仅面向 ESP32-S3 N16R8、1.54 英寸小智一体屏、带喇叭的接法。布局号 `88b6bf4e`。已在这款一体机上完成[数据保留与九玩法对照测试](../../engine/docs/development/CBR1实机对比.md)。新版应用为 1,456,560 B，已在小智扬声器版上验证。全部预装时共写入 5,821,540 B。日常使用可继续选择[稳定版](../README.md)。

**从 3.2 / 3.3 升级时，请保留原目录并在网页更新赛博鱼缸。** 若还没有签名鱼缸模块，设备会保留安装入口。新设备出厂包已含鱼缸模块。

**从 3.0 / 3.1 迁移八个旧官方玩法时，需要同步更新这八个包，切勿只刷应用。** 参阅[保留数据的升级记录](../../engine/docs/development/3.2独立玩法与实测.md)。

解压后先看“先读我.html”。从旧分区迁移时不能只刷应用。已经使用 3.2 模块包、相同布局和固定资源的设备，只有核对引导、分区表、板型、CFZ2、CBX1 和 CBR1 逐项匹配后才能单独更新应用。两个当前出厂包均为七个 BIN，只需写入实际存在的文件。九个原生玩法放在玩法库 A，B 会随新增玩法自动启用。已有设备请先备份，避免重写出厂玩法库、擦除全片或跨空洞合并写入。不要刷到普通外接屏、C3 或 8266。
