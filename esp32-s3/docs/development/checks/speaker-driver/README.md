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

可将命令中的 check.cpp 换成 [songs.cpp](songs.cpp) 测试两首实时合成曲。默认仅打印统计值。若依次传入两个输出文件名，程序会按《铃儿响叮当》《生日快乐》的顺序导出单声道 32 kHz、16 位有符号原始样本，含驱动首尾静音。

[精度测试](precision.cpp)检查 6%、25% 和满音量时的原样点误差。编译时另加扬声器版构建目录下的 src 头文件搜索路径，以使用打包后的 sounddata.h。两首合成曲和九条预置录音都要覆盖。测试仅在桌面进程中运行。

驱动测试还会检查插值的通带、阻带、群延迟、饱和与闹钟循环接缝。输出 `PASS` 表示 256 个 μ-law 码值、左右声道、分块边界、淡入淡出、停播、换曲、音量、故障恢复以及驱动释放均符合预期。测试用单线程模拟播放中收到指令的时序，实际接线、音质和双核调度仍要用实机验证。
