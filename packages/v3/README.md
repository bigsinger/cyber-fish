# 3.2 策略包与通用场景下载

[使用说明](https://bigsinger.github.io/cyber-fish/guide/#bundles) · [引擎固件](../../firmware/engine/) · [制作教程](../../engine/docs/development/3.0玩法开发.md) · [校验文件](SHA256SUMS)

## 新增玩法

[![四种花园背景](../../engine/docs/images/garden3-scenes.webp)](garden.zip)

**[下载赛博养花](https://raw.githubusercontent.com/bigsinger/cyber-fish/main/packages/v3/garden.zip)**　58,681 B。选择「全局 → 玩法主题 → ＋ 添加主题」，直接上传 ZIP，然后在顶部菜单选「赛博养花」。支持养花、换种、授粉和采收。[看玩法和源码](../../themes/garden/)

## 3.2 模块版原生策略包

**烟花至信仰之光这八份 ZIP 需要支持独立模块的 3.2 引擎。** 每份保留原有 3.0 清单、底图和 PLY3 策略，追加签名的设备模块 `play.bin` 与配套的网页预览模块 `view.bin`。鱼缸仍使用内置引擎，养花仍使用 SCN3，两份 ZIP 保持原样。清单沿用 `api=3` 和 `version=3.0.0`。

同 ID 已安装时，请在原条目选择「更新」。策略可调整控制台文案、自动调度和触摸映射。全机共用一份回滚空间。更新前检查可用容量，按完整 ZIP 向上取整至 4 KiB 预留空间。

| 玩法 ZIP | 字节 | 策略源码 |
| --- | ---: | --- |
| [赛博鱼缸](aquarium.zip) | 906 | [配置](../../themes/native/aquarium.json) |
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

在仓库根目录运行。第一条生成当前模块版，第二条生成旧版 3.0、3.1 策略包。两条命令分别输出九份原生策略包，养花由[独立构建脚本](../../themes/garden/build.py)生成。

```powershell
python -B engine/tools/native_pack.py --modules --out "$env:TEMP\native-modules"
python -B engine/tools/native_pack.py --out "$env:TEMP\native-legacy"
```

模块版使用仓库中与当前引擎配套的[签名文件和网页资源](../../themes/modules/)。单独修改策略 JSON 时无需重新编译模块。
