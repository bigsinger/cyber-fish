# 3.4 策略包与通用场景下载

[使用说明](https://bigsinger.github.io/cyber-fish/guide/#bundles) · [引擎固件](../../firmware/engine/) · [制作教程](../../engine/docs/development/3.0玩法开发.md) · [校验文件](SHA256SUMS)

## 新增玩法

![四个可直接上传的独立场景](../../engine/docs/images/four33.webp)

| 包 | 字节 | 最低引擎 | 说明 |
| --- | ---: | --- | --- |
| [赛博太阳系](solar.zip) | 102,891 | 3.2 | [八星探索、扫描与补能](../../themes/solar/) |
| [赛博壁炉](hearth.zip) | 69,916 | 3.2 | [生火、添柴与留炭](../../themes/hearth/) |
| [赛博时钟](clock.zip) | 26,354 | 3.3 | [黑底辉光管与秒表](../../themes/clock/) |
| [赛博旋转立方体](cube.zip) | 13,220 | 3.3 | [旋转、换轴与解构](../../themes/cube/) |

原来的 SCN3 与这些包共用安装入口。五个独立场景装齐后还剩两个自定义槽位，空间另计。包本身的版本号与引擎版本相互独立。

[![四种花园背景](../../engine/docs/images/garden3-scenes.webp)](garden.zip)

**[下载赛博养花](https://raw.githubusercontent.com/bigsinger/cyber-fish/main/packages/v3/garden.zip)**　58,681 B。选择「全局 → 玩法主题 → ＋ 添加主题」，直接上传 ZIP，然后在顶部菜单选「赛博养花」。支持养花、换种、授粉和采收。[看玩法和源码](../../themes/garden/)

## 九个独立模块版原生策略包

**烟花至信仰之光这八份 ZIP 需要支持独立模块的 3.2 或更新引擎。** 每份保留原有 3.0 清单、底图和 PLY3 策略，追加签名的设备模块 `play.bin` 与配套的网页预览模块 `view.bin`。**鱼缸从 3.4 开始也使用独立模块**，包含实机模拟、高清预览和受签名保护的菜单描述。老设备必须[先升级引擎](../../engine/docs/development/3.4独立鱼缸.md)。清单沿用 `api=3` 和 `version=3.0.0`。

同 ID 已安装时，请在原条目选择「更新」。策略可调整控制台文案、自动调度和触摸映射。全机共用一份回滚空间。更新前检查可用容量，按完整 ZIP 向上取整至 4 KiB 预留空间。

| 玩法 ZIP | 字节 | 策略源码 |
| --- | ---: | --- |
| [赛博鱼缸](aquarium.zip) | 89,402 | [配置](../../themes/native/aquarium.json) |
| [赛博烟花](fireworks.zip) | 9,919 | [配置](../../themes/native/fireworks.json) |
| [赛博农场](farm.zip) | 19,617 | [配置](../../themes/native/farm.json) |
| [赛博萌宠](pets.zip) | 460,081 | [配置](../../themes/native/pets.json) |
| [赛博草原](grassland.zip) | 229,249 | [配置](../../themes/native/grassland.json) |
| [赛博星海](space.zip) | 28,861 | [配置](../../themes/native/space.json) |
| [赛博夜市](market.zip) | 278,020 | [配置](../../themes/native/market.json) |
| [赛博之城](city.zip) | 274,110 | [配置](../../themes/native/city.json) |
| [信仰之光](faith.zip) | 871,603 | [配置](../../themes/native/faith.json) |

## 兼容旧引擎和重新生成

空板初始化请用[上一级目录](../)的清单与基础包。旧 3.0、3.1 固件不认识两个模块文件，需要使用不带模块的策略包。2.0 固件无法解析 PLY3。降级前请备份并恢复与目标引擎匹配的玩法目录。

在仓库根目录运行。第一条生成当前模块版，第二条生成旧版 3.0、3.1 策略包。两条命令分别输出九份原生策略包，五个 Lua 玩法分别由[养花](../../themes/garden/)、[太阳系](../../themes/solar/)、[壁炉](../../themes/hearth/)、[时钟](../../themes/clock/)与[立方体](../../themes/cube/)目录中的脚本生成。

```powershell
python -B engine/tools/native_pack.py --modules --out "$env:TEMP\native-modules"
python -B engine/tools/native_pack.py --out "$env:TEMP\native-legacy"
```

模块版使用仓库中与当前引擎配套的[签名文件和网页资源](../../themes/modules/)。单独修改策略 JSON 时无需重新编译模块。
