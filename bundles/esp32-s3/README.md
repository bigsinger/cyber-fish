# 赛博盒子 2.0 · S3 玩法包

[在线帮助](https://bigsinger.github.io/cyber-fish/guide/#bundles) · [制作新包及互动规范](../../esp32-s3/docs/development/玩法包规范.md) · [完整固件与升级](../../firmware/README.md) · [SHA-256 校验](SHA256SUMS)

本目录保留控制台直接安装的九种运行包，和[统一选包目录](../../packages/)中的同名玩法 ZIP 字节相同。无声、有声配置共用这些运行包。给新板组包请从统一目录开始，默认只装无声鱼缸。加 `--audio` 后默认选用扬声器引擎、声音包和九个玩法。两种方式都能用 `--include` 指定玩法。

手机保存下表中的 ZIP，保持压缩状态。打开盒子控制台，进入 **全局 → 玩法主题**。已经安装的包可展开后点「更新」。重新安装已删除的包时用「＋ 添加主题」。顶部菜单和自动轮换列表会一起更新。单包上限 1 MiB，更新前要有足够空间放下新包。

| 玩法 | 下载 v2.0.0 | 字节 | 画面来源 |
| --- | --- | ---: | --- |
| 赛博鱼缸 | [aquarium.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/aquarium.zip) | 346 | 使用共享美术或程序绘制 |
| 赛博烟花 | [fireworks.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/fireworks.zip) | 352 | 使用共享美术或程序绘制 |
| 赛博农场 | [farm.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/farm.zip) | 339 | 使用共享美术或程序绘制 |
| 赛博萌宠 | [pets.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/pets.zip) | 410,281 | 6 张包内底图 |
| 赛博草原 | [grassland.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/grassland.zip) | 197,530 | 3 张包内底图 |
| 赛博星海 | [space.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/space.zip) | 340 | 使用共享美术或程序绘制 |
| 赛博夜市 | [market.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/market.zip) | 244,463 | 3 张包内底图 |
| 赛博之城 | [city.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/city.zip) | 228,963 | 4 张包内底图 |
| 信仰之光 | [faith.zip](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/bundles/esp32-s3/faith.zip) | 822,775 | 10 张包内底图 |

完整出厂镜像默认预装九包，按需组合的镜像以选装清单为准。首次升级需要整机固件中的玩法初始镜像。日常在控制台更新主题即可。删除前可导出 ZIP，文件只含玩法资源与清单。更新时只保留全机最近一次更新的上一版本，可回滚或手动释放。删除会让空间重新可用，不提供删除撤销。

每个包都声明所用的 C++ 渲染器、初始元素和八个互动的时长。鱼缸、烟花、农场和星海复用固件里的资源，下载文件很小。其他五包共带 26 张底图。相同的背景和画风算法只在设备上存一份。导入包不会执行脚本。自定义包可带互动点缀和 WAV，也能从「互动」页引用共享组件。官方保留 9 个固定位置，自定义包另有 7 个位置，可安装数量还取决于剩余字节。
