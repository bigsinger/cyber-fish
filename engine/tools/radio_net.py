"""在有声版工作目录按 SDK 原始源码重编 TCP 接收窗口，不修改系统的 PlatformIO 包。"""
from pathlib import Path
from hashlib import sha256
from urllib.request import urlopen
import os

# ESP-IDF v4.4.7 的 components/lwip/lwip 子模块。保留各文件的原许可证。
REV = "a45be9e438f6cf9c54ec150581819c3b95d5af6b"
FILES = {
    "core/memp.c": "91ca3a00487d61849324ae571ac9ede550a879365c557aba38667ace122b6c00",
    "core/pbuf.c": "cd56c9b9ba5bc8ba0e4e397edc92f8aa2e0c9957a9ea06d5420c4aa6eded9030",
    "api/sockets.c": "bd9087980973935a8229f040d323463a077617b20b8a214c8a40c70806e8bc60",
    "core/tcp.c": "d73277738b100ab297d4608063b84f89a54c4a93c57395909845a8736bfb7889",
    "core/tcp_in.c": "af0b3fd7c6b03b2e15f7123785d8bf24d1fa7057ed112872a070daff8b269ea5",
    "core/tcp_out.c": "894814e50ec242c1243f6b6049f16747ce150f9427f15dac937c23b3bd3a796e",
    "api/api_msg.c": "3026e9b3347a09a9dab81f39d9015bdaeac4ec2d8f02d91cc19d73f04aecec59",
}
# SACK 会改变 tcp_pcb。重编时须同时包括分配控制块的 memp、读取乱序队列的
# pbuf、设置套接字的 sockets 和 api_msg。七个对象不可单独替换。
CONFIG = b'''#include "sdkconfig.h"
#include "esp_idf_version.h"
#if ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(4, 4, 7) || CONFIG_LWIP_TCP_MSS != 1436
#error "Recheck the pinned lwIP revision, TCP options and SDK headers"
#endif
#define CONFIG_LWIP_TCP_SACK_OUT 1
#undef CONFIG_LWIP_TCP_WND_DEFAULT
#define CONFIG_LWIP_TCP_WND_DEFAULT (16 * CONFIG_LWIP_TCP_MSS)
#undef CONFIG_LWIP_TCP_RECVMBOX_SIZE
#define CONFIG_LWIP_TCP_RECVMBOX_SIZE 18
'''


def prepare(work):
    """用同一份 SDK 配置重编整个受影响的 TCP 对象集，保持 16 位窗口。"""
    cache = work / "radio-net"
    if cache.resolve() != cache:
        raise ValueError("电台依赖目录不能为链接")
    cache.mkdir(exist_ok=True)
    local = os.getenv("CYBERBOX_LWIP_SRC")
    for path, digest in FILES.items():
        name = Path(path).name
        dest = cache / name
        obj = work / "src" / ("boxnet_" + name)
        if dest.resolve() != dest or obj.resolve() != obj:
            raise ValueError("电台依赖文件不能为链接")
        if local:
            data = (Path(local) / path).read_bytes()
        elif dest.is_file():
            data = dest.read_bytes()
        else:
            with urlopen(f"https://raw.githubusercontent.com/espressif/esp-lwip/{REV}/src/{path}", timeout=30) as f:
                data = f.read(256 * 1024)
        if sha256(data).hexdigest() != digest:
            raise ValueError(f"lwIP 源文件与 SDK 不匹配，请检查 {path}")
        if not dest.exists() or dest.read_bytes() != data:
            dest.write_bytes(data)
        obj.write_bytes(CONFIG + f'#include "../radio-net/{name}"\n'.encode())
