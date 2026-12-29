# Lua 5.4.9 核心

来源为 [Lua 官方发布目录](https://www.lua.org/ftp/) 中的 [lua-5.4.9.tar.gz](https://www.lua.org/ftp/lua-5.4.9.tar.gz)。归档大小 373,429 字节，已核对 SHA-256 为 `2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6`。随附 [MIT 许可证](LICENSE)，原文也在 [lua.h](lua.h) 末尾。再分发时请保留版权和许可声明。

取上游 `src/Makefile` 的 `CORE_O` 对应的 20 个 C 文件及其依赖头文件。去掉了文件末尾多余空行，在 [luaconf.h](luaconf.h) 的本地配置区把 `LUAI_MAXCCALLS` 设为 20，限制语法解析与通用迭代器的 C 栈递归。该数值包含内部调用。未加入命令行解释器、编译器程序、辅助库或标准库。核心自身会引用 `ldump.c` 和 `lundump.c`，宿主只用文本模式加载脚本。

## 运行边界

[宿主](../../src/scenelua.h) 校验至多 8,192 字节的 UTF-8 文本，包括可选 BOM。上传时创建临时状态，执行顶层代码并确认全局 `on` 是 Lua 函数。进入玩法重新初始化。只有实际事件才会执行 `on(event, x, y, tick)`。事件 0～7 对应互动，8 为每秒，9 为进入，10 为点击。

- 宿主仅注册 `get(i)`、`set(i,v)`、`rand(limit)`。前两者在事件中读写 0～11 号变量，写入值须为有限数，向零截断并限制在 0～255。`rand` 接受正整数，返回从 0 至 `limit - 1` 的伪随机整数。
- 每个 Lua 状态按分配请求累计至多 96 KiB，ESP32-S3 使用 PSRAM。初始化含解析的时间预算为 100 毫秒，每次回调为 20 毫秒。每次最多执行 16,384 条虚拟机指令，每 64 条检查一次。分配内存时和调用结束时也检查时间。单条指令、解析或回收内存的过程可能跨过检查点，时间预算无法保证硬实时。
- 宿主使用受保护调用。脚本无 `pcall`、库加载、文件、网络或外设接口。语法错误、运行错误、内存不足或超时会关闭状态并返回失败。仅当事件完整执行成功时才提交该次脚本的变量改动。
- S3 主循环串行提交校验和回调。首次使用创建带 12 KiB 栈的 FreeRTOS 任务，之后等待下一次请求。`close()` 释放该脚本的 Lua 状态。任务和信号量由后续脚本复用。

## 构建与桌面测试

[构建助手](../../tools/scene_lua.py) 将 C 文件与头文件复制到独立构建目录的 `src/lua/`。Lua 核心按 C 语言编译。桌面端从仓库根目录在 MSVC x64 开发人员命令提示符运行下列命令。请使用独立的临时输出目录。

```bat
if not exist "%TEMP%\scene-lua" mkdir "%TEMP%\scene-lua"
cl /nologo /O2 /EHsc /utf-8 /Iengine\src /Iengine\third_party /Fo"%TEMP%\scene-lua\\" /Fe"%TEMP%\scene-lua\lua.exe" engine\third_party\lua\*.c engine\tests\lua.cpp
"%TEMP%\scene-lua\lua.exe"
```
