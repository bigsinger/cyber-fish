# 早期开发工具

这里保留了三段可以离线复用的开发代码。归档时去掉了设备标识、固定路径、串口控制和联网操作。运行目录为本目录，依赖由使用者在本机提供。

| 归档源码 | 早期用途 | 运行条件 |
| --- | --- | --- |
| [capture_frame.py](capture_frame.py) | 从 `snapshot.py`、`captures.py`、`cyber_capture.py` 的截帧流程中提取解码步骤，检查渲染缓冲区 | Python 3 和 Pillow |
| [animate.py](animate.py) | 把早期桌面预览器生成的原始帧做成循环 GIF，多帧共用调色板以减少闪色 | Python 3 和 Pillow 9.1 或更高版本 |
| [manual.cjs](manual.cjs) | 延续 `webcheck` 的本地排版测试，检查[静态说明](../../赛博鱼缸使用说明.html)在五种宽度下的横向溢出、图片解码、页内链接和外部请求 | Node.js、playwright-core 和 Chromium，可用环境变量 `CHROME_PATH` 指定浏览器 |

## 复现方法

下面的文件名仅作示例。请将输入和输出指向自己的工作目录。两个 Python 工具都会拒绝覆盖已有文件。

```sh
python capture_frame.py recording.bin frame.png --index 0
python animate.py frames.raw loop.gif --limit 300
node manual.cjs
```

- **串口截帧**。使用保留原始字节的二进制日志。找到 `RGB565LE 240 240` 和换行符（LF 或 CRLF）后，紧接的 115200 字节是一帧。帧序号从 0 开始。截图能验证渲染结果，屏幕背光、排线和 SPI 传输仍要看实物。
- **动画导出**。输入为连续的 240 × 240 小端 RGB565 像素，不含帧头或日志。按每秒 24 帧计，默认最多读 300 帧，隔帧取样后得到约 12.5 秒的 GIF。新版 WebP 导出见 [gallery.py](../../../engine/preview/gallery.py)。
- **页面检查**。浏览器只加载本地说明文件及其内嵌资源，检查 320、390、768、1120 和 1440 像素宽度。脚本不访问鱼缸，也不保存截图。

## 其他开发记录

- 早期三场景与网页预览脚本负责调用本机编译器、转码和抽帧。对应的渲染源码在[三场景版本](../three-scenes/preview/preview.cpp)与[当前版本](../../../engine/preview/preview.cpp)。
- `cyber-work` 中的养成、宠物姿态、主题与事件测试已归入[本地检查](../../../engine/tests/checks/)。临时拼图、测试输出和重复的编译脚本未收录。
- 早期网页控制台的模拟接口依赖旧版交互，设备联调脚本还依赖本地网络和实机配置。此处仅保留可独立运行的说明页检查。硬件排障见[点屏与排障](../../点屏与排障.md)。
