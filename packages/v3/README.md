# 3.0 玩法下载

[使用说明](https://bigsinger.github.io/cyber-fish/guide/#bundles) · [引擎固件](../../firmware/engine/) · [制作教程](../../engine/docs/development/3.0玩法开发.md) · [校验文件](SHA256SUMS)

## 新增玩法

[![四种花园背景](../../engine/docs/images/garden3-scenes.webp)](garden.zip)

**[下载赛博养花](https://raw.githubusercontent.com/bigsinger/cyber-fish/main/packages/v3/garden.zip)**　58,681 B。选择「全局 → 玩法主题 → ＋ 添加主题」，直接上传 ZIP，然后在顶部菜单选「赛博养花」。支持养花、换种、授粉和采收。[看玩法和源码](../../themes/garden/)

## 更新原生玩法

已安装同名官方包时，展开原条目点「更新」。这些包沿用原 ID、原生绘图和专用互动，加入可修改的控制台文案、自动调度和触摸策略。已装 2.0 包的用户也可以继续使用旧包，添加养花无需先更新九个包。升级后可回滚最近一次更新，全机共用一份回滚空间。

| 玩法 ZIP | 字节 | 策略源码 |
| --- | ---: | --- |
| [赛博鱼缸](aquarium.zip) | 906 | [配置](../../themes/native/aquarium.json) |
| [赛博烟花](fireworks.zip) | 912 | [配置](../../themes/native/fireworks.json) |
| [赛博农场](farm.zip) | 899 | [配置](../../themes/native/farm.json) |
| [赛博萌宠](pets.zip) | 410,841 | [配置](../../themes/native/pets.json) |
| [赛博草原](grassland.zip) | 198,090 | [配置](../../themes/native/grassland.json) |
| [赛博星海](space.zip) | 900 | [配置](../../themes/native/space.json) |
| [赛博夜市](market.zip) | 245,023 | [配置](../../themes/native/market.json) |
| [赛博之城](city.zip) | 229,523 | [配置](../../themes/native/city.json) |
| [信仰之光](faith.zip) | 823,335 | [配置](../../themes/native/faith.json) |

以上 ZIP 用于 3.0 网页安装。电脑端生成初装镜像仍用[上一级目录](../)的清单与基础包。旧 2.0 固件无法识别 3.0 扩展，回退固件前应恢复对应的原始玩法目录。
