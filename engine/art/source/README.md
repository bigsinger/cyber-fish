# 赛博盒子构建素材

[项目首页](../../../README.md) · [当前固件](../../../packages/firmware/) · [原始资料与容量核对](../../../docs/history/参考板容量.md)

## 3.4.1 素材和运行包

| 用途 | 位置 |
| --- | --- |
| 重建公共资源和玩法源包 | 使用[统一入口](../../tools/build_bank.py)准备源码。S3 构建目录的 `resources/` 含 `plan.json`、`common.zip` 和九份主题源包 |
| 给现有盒子安装或更新玩法 | [packages/themes/](../../../packages/themes/) 下的 14 份运行包。九份原生 ZIP 与空板套件共用，五份 Lua 场景单独安装 |
| 按硬件选择引擎、底座、音频与预装玩法 | [packages/](../../../packages/) 的 `catalog.json` 和对应 ZIP。请保留 `themes/` 子目录层级 |
| 按需生成含图集的鱼缸归档 | [fish_bundle.py](../../tools/fish_bundle.py) `--resources "$work\resources" --out "$work\aquarium.zip"` |
| 空板初装 | [packages/firmware/](../../../packages/firmware/) |

[萌宠与信仰之光的选图规则](../../../docs/development/玩法包规范.md#稀疏背景与旧包兼容)仅用于 API 3 的模式 3、8。原始底图保留在 [engine/art/worlds/](../worlds/)。当前运行包只写入保留的图号，掩码与实际图片一一对应。安装前请看 [3.4.1 开发记录](../../../docs/development/3.4.1壁炉与精简主题.md)。

以下两份鱼缸美术归档供构建工具的 `--local-art` 参数使用。

## 鱼缸美术来源与边界

按项目所有者要求归档其提供的 FuBoTV 电子鱼缸 2.7 中文普通版美术及本项目的转换结果。保留原素材来源，未对店家美术另行授予开源许可。使用或再分发时请核对相应授权。希望完全使用自绘素材时可省略构建参数 `--local-art`。

- [factory-art.zip](factory-art.zip) 包含 23 项原厂美术和 `index.json`。来自两份通过已知长度和 SHA-256 校验的干净安装文件。9 张像素背景、9 张仿真背景、像素与仿真宠物图、两份色表及 Q 版图块合计 230,184 B。索引记录文件名、字节数、摘要、来源槽位或偏移与宠物映射。提取逻辑见 [base_assets.py](../../tools/base_assets.py)。
- [s3-art.zip](s3-art.zip) 包含 6 份转换结果。S3 使用 `src/petdata.h`、`art/themes.bin` 和 4 份网页图鉴。C3 与 ESP8266 仅读取其中的 `web/pets2.png` 与第一个包中的像素输入，其他扩展画面由仓库内的源码与美术生成。

两个包都使用 ZIP 压缩。没有包含原厂程序、原厂网页、文件系统镜像、家庭 Wi-Fi 配置、设备私有存档、密钥或整片备份。不要把素材 ZIP 当固件使用。历史备份仍按[参考板说明](../../../ports/esp8266/reference/README.md)单独管理。

## 构建与核对

三个平台的构建工具均接受 `--local-art`。[读取工具](../../tools/art_archive.py)先验证压缩包的 SHA-256，再按文件名读取美术。新检出无需导出设备数据。S3 开发目录内已有全套本机导入文件时，S3 构建优先使用这套文件。C3 和 ESP8266 直接使用本归档。

读取工具内置两份美术归档的摘要，发布目录无需额外的校验文件。核对源素材与当前发行物可参阅[离线回归](../../../docs/development/README.md#离线回归)。
