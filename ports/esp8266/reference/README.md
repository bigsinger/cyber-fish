# ESP8266EX · 电子鱼缸备份

[项目首页](../../../README.md) · [浅湾 ESP8266 移植版](../README.md) · [浅湾固件下载](../../../firmware/README.md) · [中文离线使用说明](使用说明.html) · [切换到 ESP32-S3](../../../engine/S3.md)

本页记录原系统。使用本项目开发的浅湾版请转到 [移植版说明](../README.md)，勿混用下方文件。

本目录用于备份和恢复机主的 FuBoTV 电子鱼缸 2.7 中文普通版。读取时使用 CH340 串口，芯片自报 **ESP8266EX**、26 MHz 晶振、4 MiB 闪存。操作只读取、校验和重启，未写入或擦除参考板。恢复启动后，板载首页返回 HTTP 200，129,310 字节，与备份前的页面相同。

**不能直接用于 ESP32-C3。** [ESP8266EX](https://www.espressif.com/en/products/socs/esp8266) 使用 Tensilica L106，[ESP32-C3](https://www.espressif.com/en/products/socs/esp32-c3) 使用 RISC-V。购买时还要核对屏幕型号、尺寸、引脚和整板版本。CH340 仅是 USB 转串口芯片。C3 需要原厂 C3 专版或独立移植。本次没有给 C3 或空白板试烧。

## 移植评估

这台 4 MiB 的参考板继续运行原固件。第十三阶段 S3 应用与独立背景合计约 1.94 MiB，低于 4 MiB。这个数字只计算两个文件，S3 的程序、引导、分区和外部内存依赖仍然不适用于 ESP8266。

- 原板可继续用这里的加密备份恢复。同款新板优先选干净的安装包。
- [浅湾移植版](../README.md)已采用条带绘制、压缩资源和板载网页服务。单张全屏 RGB565 缓冲就有 112.5 KiB，超过[乐鑫手册中联网时约 50 kB 的堆与数据空间](https://documentation.espressif.com/0a-ESP8266ex_datasheet_en.pdf#page=13)。
- 完整测量、预留容量与移植取舍见 [S3 容量实测](../../../engine/docs/development/按需解码与移植.md)、[参考板备份的容量核算](../../../engine/docs/development/参考板容量.md)及[分行资源实验](../../../engine/docs/development/分行资源.md)。新移植版仅做过离线测试，未对原参考板做替换。

## 目录和用途

| 文件 | 使用场合 |
| --- | --- |
| [archive/aquarium-esp8266ex-4m.gcm](archive/aquarium-esp8266ex-4m.gcm) | 原板整片镜像的加密副本，不能直接烧录 |
| [backup.py](backup.py) | 验证、导出原板镜像或从白名单重建同款板资源。脚本不连接设备 |
| `private/restore.key` | 机主的 32 字节恢复密钥。请另存于安全位置，切勿加入 Git |
| `private/esp8266ex-full-4m.bin` | 原板从 0x000000 开始的完整 4 MiB 备份，可能包含家庭 Wi-Fi、访问码和宠物存档 |
| `private/clean-esp8266ex/` | 同款空白板首选。实机应用和经过核对的原厂干净 LittleFS |
| `private/rebuilt-esp8266ex/` | 找不到原厂包时的替代方案。仅重建 22 个界面和素材文件 |

`private/` 整个目录都在 Git 之外。仅有 GitHub 副本无法解密，丢失密钥时需要原来的板子或另存的镜像。备份不提供商家源代码。不要分享个人配置或未经许可的商家文件。

## 实机核对

| 区域 | 实测 |
| --- | --- |
| 0x000000 起，943,376 字节 | 与配套库 `Assets/images/aquarium/firmware.bin` 完全相同。已排除英文及棱镜固件 |
| 0x100000 至 0x3FA000 之前 | LittleFS 2.0，381 个 8,192 字节的块。与原厂包中 22 个文件逐一比对内容相同。实机另有 4 个文件，重建时均不带入 |
| 0x3FA000 至 0x400000 之前 | 保留于整片备份，不随空白板安装包复制 |

SHA-256 校验值如下，程序会在导出前核对整片备份和主程序。原厂 LittleFS 的哈希仅适用于原厂文件，实机分区保存了用户数据，重建版本的底层排列也不同。

```text
0ff8d6040c46e4cf11206c010bd73ae02816afbad98231b5b7777b37d5c6ec6b  aquarium-esp8266ex-4m.gcm
eca59e20a8f544e2982d72f027664bd15d423b88850e71b328851dc51336f3ee  esp8266ex-full-4m.bin
551b02e9593bd3af6de438cdd037e8e90d03c2b67fa84af8cd283a666e77139a  app-0x000000.bin
f04f86666249e0c5a3c5d6e37f3749a9f08857abd2695da808e2d67e86e2164d  原厂 littlefs-0x100000.bin
```

## 验证和恢复

以下命令从仓库内的 `ports/esp8266/reference` 目录执行。建议使用 Python 3.11 和独立环境。先将另存的密钥放回 `private/restore.key`，也可以给脚本传入 `--key 密钥路径`。不带参数只在内存中解密校验。归档采用 AES-256-GCM，密钥不在密文里。

```powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
python -m pip install -r requirements.txt
python backup.py
```

### 同款空白板

原电脑已经准备好 `private/clean-esp8266ex`。换电脑后有两种方式导出。持有配套原厂资源时，使用第一条并替换实际路径。只持有 Git 仓库和密钥时，使用第二条。两种方式都会核对应用。第二种方式使用独立的空白文件系统，重新挂载并核对全部 22 份资源，无需原厂资料目录。

```powershell
python backup.py --kit "D:\原厂包\Assets\images\aquarium\littlefs.bin"
python backup.py --rebuild
```

**以下写入命令只用于确认兼容、允许覆盖的同款空白 ESP8266EX。** 先通过串口列表核对设备，端口号会变化。已有数据时先读回另存，不要直接覆盖。脚本示例使用 esptool 4.x 的命令名。参阅[乐鑫 esptool 说明](https://docs.espressif.com/projects/esptool/en/latest/esp8266/esptool/basic-commands.html)。

```powershell
python -m serial.tools.list_ports -v
$port = Read-Host '输入新板的串口号'
python -m esptool --chip esp8266 --port $port flash_id
```

仅在识别为 ESP8266EX、容量 4 MB 并确认目标是新板后执行。使用重建版本时改用 `private\rebuilt-esp8266ex`。两个文件必须来自同一套安装包。

```powershell
$kit = 'private\clean-esp8266ex'
python -m esptool --chip esp8266 --port $port --baud 460800 write_flash 0x000000 "$kit\app-0x000000.bin" 0x100000 "$kit\littlefs-0x100000.bin"
```

确认工具报告写入校验通过，重启观察屏幕和板载控制台。新板需要重新配置 Wi-Fi。没有在原参考板执行上述写命令。

### 原板整片恢复

先运行 `python backup.py --extract`，将核验后的镜像导出到 `private/`。同名文件内容不同会拒绝覆盖。用下列读取命令备份原板当前状态，端口需要重新核对。

```powershell
$port = Read-Host '输入原板的串口号'
$backup = "E:\temp\esp8266-before-$(Get-Date -Format yyyyMMdd-HHmmss).bin"
python -m esptool --chip esp8266 --port $port --baud 460800 read_flash 0x000000 0x400000 $backup
```

只有确实要把**原板**回滚到归档时刻，才执行下行。这会覆盖当前的网络配置和宠物进度。无需为了检查备份而回刷。

```powershell
python -m esptool --chip esp8266 --port $port --baud 460800 write_flash 0x000000 private\esp8266ex-full-4m.bin
```
