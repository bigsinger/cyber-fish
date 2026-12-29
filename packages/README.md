# 赛博盒子 · 按需选装

[返回首页](../README.md) · [在线使用说明](https://bigsinger.github.io/cyber-fish/guide/#bank) · [整套出厂包](../firmware/engine/) · [引擎与资源布局](../engine/README.md)

## 已有盒子

打开盒子的控制台，进入「全局 → 玩法主题」。从下面挑一个玩法，下载对应 ZIP 后在控制台里添加或更新。删除玩法会释放它的运行包，已有的固定素材还留在盒子里。更新需要临时可用空间，留意控制台的余量和回滚记录。

| 玩法 | 可直接装入控制台的 ZIP | 玩法 | 可直接装入控制台的 ZIP |
| --- | --- | --- | --- |
| 赛博鱼缸 | [aquarium.zip](aquarium.zip) | 赛博烟花 | [fireworks.zip](fireworks.zip) |
| 赛博农场 | [farm.zip](farm.zip) | 赛博星海 | [space.zip](space.zip) |
| 赛博萌宠 | [pets.zip](pets.zip) | 赛博草原 | [grassland.zip](grassland.zip) |
| 赛博夜市 | [market.zip](market.zip) | 赛博之城 | [city.zip](city.zip) |
| 信仰之光 | [faith.zip](faith.zip) | | |

## 空板按空间组合

本目录是一次构建的完整输出。保留 [catalog.json](catalog.json)、[engine.zip](engine.zip)、[common.zip](common.zip) 和要用的玩法即可。引擎、公共底座只用于电脑端组合，不能上传到玩法列表。

- 引擎含引导、分区表、应用、网页控制台和浏览器绘图程序。当前清单适配小智 1.54 英寸带扬声器的硬件，要求 ESP32-S3、16 MiB 闪存、8 MiB PSRAM。打包入口统一，硬件标识、引脚、指令集、分区要求仍然有效。
- 公共底座包含链接后的只读映射、基础图块及鱼缸图集。启动仍需其中的固定资源，包括部分玩法专属素材。要查看图片、语录、音频和声效源包，请打开[按素材归类的目录](../bundles/universal/esp32-s3/)。两个目录中的同名 ZIP 用途不同，不能混搭。
- 玩法按 4 KiB 页分配，保持官方槽位编号。仅预装农场和星海占 8,192 B，九个全部预装占 1,929,216 B。两个数字均不含 8,192 B 目录、引擎和公共底座。少装玩法可给自定义包留空间，当前引擎依然需要 16 MiB 布局。

在仓库根目录安装构建依赖，查看预算或生成空板所需的分段镜像。Python 需要 Pillow 和 zopfli。省略 `--include` 会选择全部玩法，省略 `--out` 只检查文件和打印预算。

```powershell
python engine/pack.py --flash 16 --include farm space
python engine/pack.py --flash 16 --include farm space --out E:\temp\cyberbox-first
python engine/pack.py --flash 16
```

工具按清单逐个核对所选文件、硬件和布局。空板初始化时按文件名中的十六进制偏移逐段写入，只写输出中实际存在的 BIN。请勿把段间空洞填满后整片覆盖。已有设备应先看[迁移限制](../engine/README.md)，请勿用出厂目录覆盖自己的玩法和资源。

完整构建会在仓库外的工作目录生成 `packages/`，供分发和重新组合。离线回归使用 `python engine/tests/test_packages.py`。脚本不连接开发板。
