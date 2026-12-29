# 星灯小渡

[下载示例包](lantern.zip) · [查看绘图和动画源码](build.py)

![网页预览渲染的月下青山、流星、唤萤和灯阵](preview.png)

在支持 FX01 的赛博盒子上，打开「全局 → 玩法主题」，添加 `lantern.zip` 并切换到「星灯小渡」。轻点预览放一盏孔明灯，观察小船到岸时减速、停顿、折返。试试「流星」，星尾会留在流星刚刚经过的位置。再点「花火」，一批星火会同时飞散，受重力影响向下弯曲，最后淡出。

这个独立示例有月下青山和暮霞渡口两幅背景。可分别开关乌篷船、孔明灯、流萤和水光。八个动作依次是放灯、唤萤、流星、星雨、飞花、月华、灯阵和花火。三个计数由事件规则写入。包里没有 Lua 脚本、网页代码或外部依赖。原来十个玩法无需更新。旧引擎会拒绝含 FX01 的包。

## 修改示例

在仓库根目录运行以下命令，需要 Python 和 Pillow。先导出源图及场景表，在临时目录修改 `scene.json` 后执行第二条命令。新包与示例并存时，请一并修改 `manifest.json` 中的 `id` 和 `name`。

```powershell
python -B themes/lantern/build.py --export "$env:TEMP/river" --out "$env:TEMP/original.zip"
python -B engine/tools/scene_pack.py --source "$env:TEMP/river" --out "$env:TEMP/river.zip"
```

不传参数运行 `build.py` 会在当前示例目录重新生成 `lantern.zip`。图片由代码按像素绘制，随机种子固定。

## 给精灵添加一条轨迹

在 `sprites` 的单个对象里设置 `keyframes` 和 `playback`。以下配置从图集左上角取乌篷船，沿水面往返，并叠加原有的上下起伏。

```json
{
  "sx": 0, "sy": 0, "w": 110, "h": 63, "x": 26, "y": 133,
  "element": 0, "motion": 1, "dy": 2, "periodMs": 2800,
  "playback": "pingpong",
  "keyframes": [
    {"atMs": 0, "ease": "smoothstep"},
    {"atMs": 16000, "dx": 85, "dy": 10}
  ]
}
```

- 每条轨迹有 2～16 个关键帧。`atMs` 从 0 开始，严格递增，最大 60000。绑定 `op` 后使用该动作已经过的毫秒数，否则使用场景时钟。
- `dx`、`dy` 是相对于精灵原位置和原运动的像素偏移，范围为 −512～512，默认 0。向右、向下为正。`alpha` 是 0～255 的不透明度，默认 255。图集的透明色键始终透明。
- `ease` 决定当前帧到下一帧的插值。默认 `linear` 匀速，`hold` 保持到下一帧，`easeIn` 二次加速，`easeOut` 二次减速，`easeInOut` 先加速再减速，`smoothstep` 用三次曲线平滑起停。
- `playback` 默认 `once`，到末帧后保持。可选 `loop` 循环，或 `pingpong` 往返。循环时长由最后一个 `atMs` 决定。动作结束会隐藏绑定了该动作的精灵。

## 用一张图块发射粒子

给精灵设置 `particles` 后，每个粒子都使用这张图块，发射点自身不显示。以下配置取图集中的金色星火，绑定第八个动作。

```json
{
  "sx": 150, "sy": 0, "w": 9, "h": 9, "x": 107, "y": 53, "op": 7,
  "particles": {
    "count": 21, "mode": "burst", "lifeMs": 1650, "seed": 33,
    "jitterX": 61, "jitterY": 52, "vy": -34, "gravity": 109, "fadeMs": 880
  }
}
```

| 字段 | 单位与范围 | 行为 |
| --- | --- | --- |
| `count` | 1～64，必填 | 一组粒子的数量 |
| `mode` | 默认 `stream` | 按寿命均匀错开发射并循环。选 `burst` 时同时发射一次，适合绑定动作 |
| `lifeMs` | 100～10000 毫秒 | 单个粒子寿命，默认 1000 |
| `seed` | 0～65535 | 同一时刻用同一颗种子重建轨迹，默认 1 |
| `spreadX`、`spreadY` | 各 0～240 像素 | 水平和垂直随机起点偏移的最大绝对值 |
| `vx`、`vy` | 各 −512～512 像素/秒 | 运动初速度 |
| `jitterX`、`jitterY` | 各 0～512 像素/秒 | 两个方向初速度的随机变化幅度 |
| `gravity` | −1024～1024 像素/秒² | 正值下落，负值上浮 |
| `fadeMs` | 0 至 `lifeMs` 毫秒 | 寿命末尾线性淡出，0 表示不淡出 |

表中没有单独标注默认值的数值字段默认为 0，`count` 除外。所有数值均为整数。发射器可同时设置关键帧，粒子出生时采样当时的位置与透明度，之后按独立轨迹运动。多帧图块按粒子自身年龄播放。元素、变量、背景、画风和动作仍决定整组的可见性。条件只控制显隐，重新显示时按当前时钟取样。

## 容量与验证

每个场景最多 64 个带扩展的精灵，所有发射器合计最多 128 个粒子，粒子图块最多 32 × 32。按每组 `count × w × h` 求和，不能超过 49,152 像素，即使各组绑定不同动作也一起计算。

[打包器](../../engine/tools/scene_pack.py)把扩展写在 SCN3 规则表之后，整份 `scene.bin` 仍限制在 8192 字节。没有扩展的包不会增加任何字节。设备和网页共用[校验](../../engine/src/scenefxformat.h)与[绘制](../../engine/src/scenefx.h)代码，直接根据快照和粒子出生时刻计算当前帧，无需逐帧同步粒子列表。

运行 `python -B engine/tests/test_scene_pack.py` 检查打包和边界。使用 MSVC x64 开发人员命令行或 GCC 环境，安装 Node 后执行 `python -B engine/tests/scene_pixels.py`，可对比 C++ 绘制和网页 WebAssembly 输出的每个 RGB565 像素。
