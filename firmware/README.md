# 赛博盒子与浅湾固件下载

[项目首页](../README.md) · [美术来源](../assets/README.md) · [发布包 SHA-256](SHA256SUMS)

本目录保存从项目源码生成的构建，便于按芯片和容量选择。S3 已在 N16R8 实机升级，验证了应用、原背景包、分区表、存档和脱离浏览器的天气查询。ESP8266 移植版和 C3 仅编译及离线测试，待实机验收。未改动 ESP8266 参考板。

| 芯片 | 版本 | 应用字节 | ZIP 下载 |
| --- | --- | ---: | --- |
| ESP8266 4 MiB | 原厂美术 · 基础 | 608,112 | [esp8266-local-base.zip](esp8266-local-base.zip) |
| ESP8266 4 MiB | 原厂美术 · 扩展 | 778,064 | [esp8266-local-extra.zip](esp8266-local-extra.zip) |
| ESP8266 4 MiB | 自绘美术 · 基础 | 622,096 | [esp8266-public-base.zip](esp8266-public-base.zip) |
| ESP8266 4 MiB | 自绘美术 · 扩展 | 792,000 | [esp8266-public-extra.zip](esp8266-public-extra.zip) |
| ESP32-C3 4 MiB | 原厂美术 · 基础 | 1,346,432 | [esp32-c3-local-base.zip](esp32-c3-local-base.zip) |
| ESP32-C3 4 MiB | 原厂美术 · 扩展 | 1,517,808 | [esp32-c3-local-extra.zip](esp32-c3-local-extra.zip) |
| ESP32-S3 N16R8 | 赛博盒子 · 原厂美术 · 全天 88 星座、无损增量预览与组合轮换 | 1,993,168 | [esp32-s3-local.zip](esp32-s3-local.zip) |

`local` 表示使用归档原厂素材，`public` 表示自绘版。S3 使用赛博盒子，低配移植版沿用浅湾。`extra` 已包含基础包。S3 应用字节数不含独立的 319,844 B 鱼缸主题包和 575,054 B 多玩法美术包。此处没有店家原固件和用户的设备快照。

**天气支持**　ESP8266 两档均停用天气，控制台提示“设备资源有限，天气暂不可用”。S3 与 C3 均可联网自主查询，支持关闭网页后继续更新。详见[组件与测试](../esp32-s3/docs/development/屏幕组件.md)。

## 如何使用

1. 先核对芯片、板型、容量、屏幕和引脚。点 ZIP 文件后在 GitHub 下载原始文件。核对外层 [SHA256SUMS](SHA256SUMS)，解压后按包内同名清单核对每个文件。
2. 打开包内中文 `使用说明.html`。上电运行后默认热点 `cyber-fish`，密码 `12345678`，浏览器访问 [直连地址](http://192.168.4.1/)。默认热点口令公开，建议在控制台中启用访问码。
3. 各镜像名称中的十六进制数为该芯片的写入起点。请只使用同一 ZIP 内的文件，保留已有设备的完整备份。不同芯片和不同存储布局不能混用。切勿将 ESP8266 移植版当作参考板恢复包。

| 目标板 | 压缩包内的镜像 |
| --- | --- |
| [ESP8266 D1 mini](../esp8266/portable/README.md) | 单文件，含引导、程序、网页与资源，起点 0。使用独立存档，和店家系统布局不同。 |
| [ESP32-C3](../esp32-c3/README.md) | 引导 0、分区表 0x8000、应用 0x10000。 |
| [ESP32-S3](../esp32-s3/docs/编译与烧录.md) | 引导 0、分区表 0x8000、应用 0x10000、主题 0x800000、多玩法美术 0xB00000。从旧 1.94 MiB 应用槽迁移时，备份后更新分区表与应用。新槽为 7.94 MiB，原 VFS 空间已并入。相同新布局可保留分区表。 |

## 如何重新打包

在仓库根目录运行，`--work` 指向各自已完成完整编译的工作目录。脚本限定输入文件名、核对工作目录标记和镜像校验，再把说明、清单和固件打包。它不扫描设备或备份目录。

```powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
python -B firmware/package.py esp8266 --work E:\temp\fish-8266
python -B firmware/package.py esp8266 --art public --work E:\temp\fish-8266
python -B firmware/package.py esp32-c3 --work E:\temp\cyber-fish-c3
python -B firmware/package.py esp32-s3 --work E:\temp\cyber-fish-s3\local
```

ESP8266、C3 需要同时准备同一素材的基础版和扩展版。S3 传入单个工作目录。构建时间、路径和依赖版本可能影响二进制摘要，请使用与所选压缩包同时提交的清单。
