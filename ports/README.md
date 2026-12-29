# 4 MiB 板适配

[项目首页](../README.md) · [引擎与分区](../engine/) · [现成固件](../firmware/)

两个适配都从 [engine/src/](../engine/src/) 和 [engine/web/](../engine/web/) 取共享代码。ESP8266 还复用 C3 的条带绘制、资源生成和预览测试。修改通用逻辑请优先在 `engine/` 维护一份，构建时保留完整仓库。

| 板子 | 适配内容 | 离线资料 |
| --- | --- | --- |
| [ESP32-C3](esp32-c3/) | 无 PSRAM 的条带绘制、分区、精简资源和网页。保留单鱼缸及六、九玩法构建 | [使用说明](esp32-c3/使用说明.html) · [后台测试](esp32-c3/tests/后台测试.md) |
| [ESP8266](esp8266/) | 独立启动、SPI、网络与存档，保留单鱼缸构建 | [使用说明](esp8266/使用说明.html) · [存档测试](esp8266/tests/存档测试.md) |

当前这两种移植在编译时选定玩法。小智 S3 的 CBR1 固件依赖 16 MiB 分区和 PSRAM，即使只选择一个玩法，也不能直接刷到这两种板上。

## 离线检查

安装[构建依赖](../engine/requirements.txt)后，在仓库根目录执行以下命令。它们只准备临时构建目录、素材和控制台，不操作串口。

~~~powershell
python -B ports/esp32-c3/tools/build_c3.py --box --local-art --prepare-only --work E:\temp\cyberbox-c3
python -B ports/esp8266/tools/build_8266.py --local-art --prepare-only --work E:\temp\cyberbox-8266
~~~

## 原参考板

[原系统的备份与恢复](esp8266/reference/)单独归档。已有仓库拉取更新后，Git 不会移动被忽略的本机文件。若手边保留了原板的私有材料，请在使用恢复工具前核对 `ports/esp8266/reference/private/`。请勿提交私有文件或密钥。
