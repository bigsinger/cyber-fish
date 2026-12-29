# 三场景过渡版

这是初次点屏后、加入板载网页前的程序归档。与[第一版](../first-light/src/main.cpp)相比，它把渲染与面板传输拆成两个任务，并加入仿真鱼、场景切换和钓鱼。当前使用的编译入口是仓库根目录的 [tools/build_bank.py](../../../engine/tools/build_bank.py)，本目录仅供追溯。

| 文件 | 研究内容 |
| --- | --- |
| [main.cpp](src/main.cpp) | ESP32-S3 初始化、硬件 SPI、双缓冲队列和 BOOT 按键 |
| [pond.h](src/pond.h) | 场景、鱼体、投喂、抛竿和事件状态 |
| [swim.h](src/swim.h) | 逐帧运动和绘制顺序 |
| [preview.cpp](preview/preview.cpp) | 固定步长导出桌面预览 |
| [pack-scenes.ps1](art/pack-scenes.ps1) | 历史三幅背景的 RGB565 数据转换 |

旧版的 `src/water.h`、`src/natural.h` 和 `src/fishdata.h` 归档时与[主程序目录](../../../engine/src/)中的同名文件相同。复现历史程序时，可在独立临时目录复制本目录及以上三个文件。历史背景头文件 `src/scenes.h` 由使用者在本地用有权使用的三张 240 × 240 PNG 生成。文件名为 `real-scene-0.png` 至 `real-scene-2.png`，命令为 `.\art\pack-scenes.ps1 -Source <图片目录>`。旧素材未随源码发布。

早期程序的背景直接编入应用，三个场景共用 345,600 字节未压缩像素。现行版的 18 幅位图改放在单独的闪存区域，其余场景实时绘制，具体分区与升级方法见[编译与烧录](../2.0编译与烧录.md)。
