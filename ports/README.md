# 4 MiB 硬件适配

[项目首页](../README.md) · [共享引擎](../engine/) · [赛博鱼缸 ZIP](../packages/themes/aquarium.zip) · [参考板备份](esp8266/reference/)

**目前只提供源码，等待对应实物再交叉编译和验证。** 仓库的预编译固件仅适用于标明的 S3 硬件。C3 与 ESP8266 均按 4 MiB、无 PSRAM、无声单鱼缸设计。

## 三种芯片共用什么

统一入口为 [build_bank.py](../engine/tools/build_bank.py)。三种芯片共用鱼缸动画、CBR1 资源格式、CBP2 双目录、PLY3 互动策略、[原生主题定义](../themes/native/aquarium.json)和[发行工具](../engine/pack.py)。按实际硬件选择驱动和可用能力。原有单独发布的基础版、扩展版及 C3 六玩法、九玩法构建已停用。

| 项目 | [ESP32-C3](esp32-c3/) | [ESP8266](esp8266/) |
| --- | --- | --- |
| 构建参数 `--hardware` | `esp32-c3` | `esp8266` |
| 每批绘图 | 240 × 48 行 | 240 × 8 行 |
| 固定图集 | `0x200000` 起，192 KiB | `0x0D0000` 起，192 KiB |
| 玩法库 | `0x280000` 起，320 KiB | 相同 |
| 存档和留言 | NVS，留言从 `0x3C0000` 开始 | `0x320000` 和 `0x330000` |

不同指令集需要各自的硬件镜像。[条带绘制](../engine/src/stripeart.h)、[网页及素材准备](../engine/tools/portable_build.py)、[时钟](../engine/src/clockservice.h)也由引擎统一维护。两者直接读取和 S3 相同的鱼缸 ZIP，执行其中的互动策略，绘制和预览由本机适配的共享源码实现。S3 专属原生模块及预览二进制只保留在 ZIP 中。当前两种小板不支持加载 Lua、执行 S3 机器码、切换其他玩法或播放音频。未经硬件验证，不把 S3 帧率或旧版容量当作本版指标。

## 主题更新设计

在小板控制台的「设置 → 玩法主题」查看当前版本，选择 `aquarium.zip` 上传。更新后核对版本、动作名称及动画。需要恢复时用「回滚」。错误的芯片固件、其他主题和完整美术归档均不能在这里安装。

- 同一份出厂 ZIP 为 89,402 字节。两个目录页合计 8 KiB，剩余 78 页供当前包、上版和写入中的包共享。每个包最多 26 页，即 106,496 字节。
- 上传时先写空闲页。初次安装或更新成功后再提交另一份目录。网页请求携带目录序号，过时请求需刷新后重试。
- 固定图集和玩法包独立。更新互动策略不要求重写图集。改动固件布局、换芯片或从旧的内嵌资源系统迁移时，不能只上传 ZIP。

## 无板验证

在仓库根目录运行。前两条准备命令生成网页预览、素材和待编译源码，不调用平台编译器，不连接串口。后续 C++ 测试需要桌面编译器。浏览器测试还需要 Node.js、Playwright 和 Chromium。

~~~powershell
$env:TEMP = 'E:\temp'
$env:TMP = $env:TEMP
$work = Join-Path $env:TEMP ('box-' + [guid]::NewGuid().ToString('N'))
python -B engine/tools/build_bank.py --hardware esp32-c3 --local-art --prepare-only --work "$work\c3"
python -B engine/tools/build_bank.py --hardware esp8266 --local-art --prepare-only --work "$work\8266"
python -B engine/tests/test_portable_bank.py
python -B engine/tests/portableplay.py
python -B engine/tests/portableevents.py --c3 "$work\c3" --esp8266 "$work\8266"
python -B engine/tests/renderer.py --work "$work\c3"
python -B engine/tests/renderer.py --work "$work\8266" --esp8266
node engine/tests/web_portable.cjs "$work\c3" "$work\8266"
~~~

桌面回归覆盖异常包、模拟写入中断、回滚、独立动作开关与定时触发。两种条带路径各 109 帧，共对照 6,278,400 个像素，输出一致。另与完整帧参考值对照，每条路径 42 种组合、226 帧，差异为零。以上只验证软件逻辑。

拿到实物后先核对芯片、引脚、闪存容量和保留区，再使用对应硬件参数构建。对照实际链接结果、启动日志、联网堆内存、预览与屏幕表现进行验收。参考板原系统单独保存，不参与上述测试。
