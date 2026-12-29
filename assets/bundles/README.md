# 小智 S3 扬声器版构建素材

[3.4.1 壁炉与精简主题](../../engine/docs/development/3.4.1壁炉与精简主题.md) · [框架与容量](../../engine/README.md) · [控制台使用说明](https://bigsinger.github.io/cyber-fish/guide/#bank) · [源素材说明](../README.md)

本目录保存**供重新链接的 CBR1 源素材**。重建时把 [plan.json](plan.json)、[公共包](common.zip) 和九份主题源包放在同一目录。清单记录扬声器版布局 `88b6bf4e`。每份主题源包内含 `play.zip`，与相应的 PLY3 运行包共用实机模块、网页预览模块和策略。

- 手机安装或更新请直接选 [packages/themes/](../../packages/themes/) 中的单个运行包。14 款玩法中，五个 Lua 场景无需链接 CBR1。首次升级请核对[鱼缸兼容性](../../engine/docs/development/3.4独立鱼缸.md)和[其余八个原生模块的迁移说明](../../engine/docs/development/3.2独立玩法与实测.md)。
- 电脑为小智空板组装固件请使用 [packages/](../../packages/) 和下级 `themes/`，也可下载[初装套件](../../firmware/engine/)。发行目录的 [common.zip](../../packages/common.zip) 是链接后的无声公共底座。本目录的同名文件按图片、语录、音频、声效归档，不能直接替换底座。
- 公共包及草原、夜市、之城的 13 段 WAV 在发行时汇入 [audio.zip](../../packages/audio.zip)，用 `--audio` 选择扬声器引擎并写入声音。组包工具按清单核对资源和布局，发行时无需单独的校验文件。

| 资源包 | 主要内容 |
| --- | --- |
| [公共](common.zip) | 图片、语录、音频、声效，含共用字模和节日点缀 |
| [赛博鱼缸](aquarium.zip) | 鱼群图集、背景、预览与田园宠物 |
| [赛博烟花](fireworks.zip) | 烟花场景 |
| [赛博农场](farm.zip) | 农场场景、作物与小动物 |
| [赛博萌宠](pets.zip) | 运行包保留 0、3、5 号场景，源包另含 CBX1 兼容图块 |
| [赛博草原](grassland.zip) | 草原场景与专属动作声音 |
| [赛博星海](space.zip) | 星图、字幕与星座数据 |
| [赛博夜市](market.zip) | 夜市场景与专属动作声音 |
| [赛博之城](city.zip) | 交通场景与专属动作声音 |
| [信仰之光](faith.zip) | 运行包保留 0、2、3、4、7、8 号场景 |

## 与旧包的兼容规则

只有 API 3 的模式 3（萌宠）和 8（信仰之光）允许精简背景。内部 `play.zip` 的 `scenes/mask.bin` 使用两字节小端掩码，置位图号必须与 `scenes/*.rgbz` 完全一致。原图保留在 [engine/art/worlds/](../../engine/art/worlds/)，图号不重排。旧全图包省略掩码，仍须包含对应的全部图。预览、换景和存档的处理见[玩法包规范](../../engine/docs/development/玩法包规范.md#稀疏背景与旧包兼容)。

同布局的主题源包可由控制台提取内部运行包，固定资源和图集仍需重新链接。用[发行回归](../../engine/docs/development/checks/bank_delivery.py)核对源包、发行物和出厂分段。原厂素材沿用原有授权，请保留来源说明。
