# 小智 S3 扬声器版资源库

3.4 保留 CBR1 固定资源，九个原生主题的 `play.zip` 都含设备和网页模块。升级前请核对[鱼缸兼容性](../../engine/docs/development/3.4独立鱼缸.md)和[其余八个原生模块的迁移说明](../../engine/docs/development/3.2独立玩法与实测.md)。

[框架与容量](../../engine/README.md) · [控制台使用说明](https://bigsinger.github.io/cyber-fish/guide/#bank) · [源素材说明](../README.md)

本目录保存**供重新链接的源素材**。为了安装单个玩法或为新板预装几个玩法，请改用[统一选包目录](../../packages/)。这里的 common.zip 供检查和链接源素材，统一目录的同名文件是链接后的无声底座。统一发行时，公共包与草原、夜市、之城的 13 个 WAV 会单独归入 [audio.zip](../../packages/audio.zip)，加 `--audio` 才会在组包时写入。请分别按各自目录的清单校验。

本组适用于布局 `88b6bf4e` 的 CBR1 开发版。重组镜像请将 [plan.json](plan.json)、[公共包](common.zip) 和九个主题 ZIP 放在同一目录，用 [SHA256SUMS](SHA256SUMS) 核对。

| 资源包 | 主要内容 |
| --- | --- |
| [公共](common.zip) | 图片、语录、音频、声效，含共用字模和节日点缀 |
| [赛博鱼缸](aquarium.zip) | 鱼群图集、背景、预览与田园宠物 |
| [赛博烟花](fireworks.zip) | 烟花场景 |
| [赛博农场](farm.zip) | 农场场景、作物与小动物 |
| [赛博萌宠](pets.zip) | 六张场景与兼容底图 |
| [赛博草原](grassland.zip) | 草原场景与专属动作声音 |
| [赛博星海](space.zip) | 星图、字幕与星座数据 |
| [赛博夜市](market.zip) | 夜市场景与专属动作声音 |
| [赛博之城](city.zip) | 交通场景与专属动作声音 |
| [信仰之光](faith.zip) | 十张场景 |

各主题还带有自己的语录和 `play.zip`。手机端选择同布局主题 ZIP 会提示仅上传内部运行包。稳定版请直接使用[独立运行包](../../packages/)。公共包和固定图集不支持网页覆盖。保留来源说明，原厂素材不随项目重新授权。
