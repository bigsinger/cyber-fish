# 赛博盒子构建素材

[项目首页](../README.md) · [预编译固件](../firmware/README.md) · [导出和容量核对](../engine/docs/development/参考板容量.md)

[bundles/](bundles/) 保存 CBR1 构建所用的公共素材和九份主题源包。要给盒子直接添加玩法，请下载 [packages/](../packages/) 中的运行包。下方两份美术归档供构建脚本的 `--local-art` 参数使用。

## 鱼缸美术来源与边界

按项目所有者要求归档其提供的 FuBoTV 电子鱼缸 2.7 中文普通版美术及本项目的转换结果。保留原素材来源，未对店家美术另行授予开源许可。使用或再分发时请核对相应授权。希望完全使用自绘素材时可省略构建参数 `--local-art`。

- [factory-art.zip](factory-art.zip) 包含 23 项原厂美术和 `index.json`。来自两份通过已知长度和 SHA-256 校验的干净安装文件。9 张像素背景、9 张仿真背景、像素与仿真宠物图、两份色表及 Q 版图块合计 230,184 B。索引记录文件名、字节数、摘要、来源槽位或偏移与宠物映射。提取逻辑见 [base_assets.py](../engine/tools/base_assets.py)。
- [s3-art.zip](s3-art.zip) 包含 6 份转换结果。S3 使用 `src/petdata.h`、`art/themes.bin` 和 4 份网页图鉴。C3 与 ESP8266 仅读取其中的 `web/pets2.png` 与第一个包中的像素输入，其他扩展画面由仓库内的源码与美术生成。

两个包都使用 ZIP 压缩。没有包含原厂程序、原厂网页、文件系统镜像、家庭 Wi-Fi 配置、设备私有存档、密钥或整片备份。不要把素材 ZIP 当固件使用。历史备份仍按[参考板说明](../ports/esp8266/reference/README.md)单独管理。

## 构建与核对

三个平台的构建工具均接受 `--local-art`。[读取工具](../engine/tools/art_archive.py)先验证压缩包的 SHA-256，再按文件名读取美术。新检出无需导出设备数据。S3 开发目录内已有全套本机导入文件时，S3 构建优先使用这套文件。C3 和 ESP8266 直接使用本归档。

| 文件 | SHA-256 |
| --- | --- |
| factory-art.zip | `67633f6e918a6c627056d22ba60023cee0b452a103481cc9a82ba1a4f2edd92c` |
| s3-art.zip | `ffedc725ed1a3c6f27e52358795b4f917ceda8c25891e6d56d99cf554544b05d` |
