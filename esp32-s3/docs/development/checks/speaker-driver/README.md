# 扬声器驱动离线测试

在本目录打开终端，用 C++11 或更高版本编译。测试直接引用固件中的 `speakerdriver.h`，只在本次编译时用 `mock` 目录代替板端接口，无需连接设备或安装 ESP-IDF。

Windows PowerShell 可使用项目已有的 Zig 工具链。请将系统临时目录指向项目使用的临时盘。

```powershell
$out = Join-Path $env:TEMP 'speaker-check.exe'
python -m ziglang c++ -std=c++11 -nostdlib++ -I mock -I ../../../../src check.cpp -o $out
if ($LASTEXITCODE -eq 0) { & $out }
```

使用 GCC 或 Clang 时，在终端执行以下命令。

```sh
out="$(mktemp -d)/speaker-check"
c++ -std=c++11 -I mock -I ../../../../src check.cpp -o "$out" && "$out"
```

输出 `PASS` 表示 256 个 μ-law 码值、左右声道、分块边界、淡入淡出、停播、换曲、音量、故障恢复以及驱动释放均符合预期。测试用单线程模拟播放中收到指令的时序，实际接线、音质和双核调度仍要用实机验证。
