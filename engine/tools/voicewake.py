"""在带麦克风的 ESP32-S3 构建副本中放入离线 WakeNet9、AEC 和 MultiNet 5 Q8。外置命令模型不打入应用。"""
from pathlib import Path
import zipfile

SOURCE = Path(__file__).resolve().parents[1] / "third_party/wakenet9/esp-sr-1.9.5-s3.zip"
MN = SOURCE.parents[1] / "multinet5/esp-sr-1.9.5-mn5-s3.zip"
MN_FILES = ("esp_mn_iface.h", "libmultinet5.a")
LIBS = ("multinet5", "wakenet", "esp_audio_processor", "dl_lib", "c_speech_features", "hufzip")
HEADERS = ("dl_lib.h", "dl_lib_matrix.h", "dl_lib_matrixq.h", "dl_lib_matrixq8.h",
           "dl_lib_coefgetter_if.h", "esp_wn_iface.h", "model_path.h", "esp_aec.h")

# 模型描述符等同于 ESP-SR srmodel_load 的单模型结果。按官方接口暴露只读常量。
# 指针来自固件映射区，无需挂载 SPIFFS 或覆盖原有资源和留言分区。
ADAPTER = """
#include <stdint.h>
#include "model_path.h"
#include "wn_weights.h"
static char name[] = "wn9_nihaoxiaozhi_tts";
static char *names[] = {name};
static char *info[] = {(char *)wake_description};
static char data_name[] = "wn9_data", index_name[] = "wn9_index", info_name[] = "_MODEL_INFO_";
static char *files[] = {data_name, index_name, info_name};
static char *entries[] = {(char *)wake_data, (char *)wake_index, (char *)wake_metadata};
static int sizes[] = {sizeof(wake_data), sizeof(wake_index), sizeof(wake_metadata)};
static srmodel_data_t model = {3, files, entries, sizes};
static srmodel_data_t *models[] = {&model};
static srmodel_list_t bank = {
    .model_name = names, .model_info = info, .num = 1, .model_data = models
};
char *get_model_base_path(void) { return 0; }
#include "mn_adapter.h"
"""


def _array(kind, name, data):
    rows = [",".join(map(str, data[i:i+64])) for i in range(0, len(data), 64)]
    return "static " + kind + " " + name + "[] __attribute__((aligned(16))) = {\n" + ",\n".join(rows) + "\n};\n"


def prepare(work):
    work = Path(work).resolve()
    dest = work / "voicewake"
    adapter = work / "src/voicewake_model.c"
    ini = work / "platformio.ini"
    files = list(HEADERS) + ["lib" + k + ".a" for k in LIBS if k != "multinet5"]
    for f in [dest, ini, adapter, dest / "wn_weights.h"] + [dest / n for n in [*files, *MN_FILES, "mn_adapter.h"]]:
        if f.is_symlink() or work not in f.resolve().parents:
            raise ValueError("唤醒模块的构建输出超出工作目录")
    dest.mkdir(exist_ok=True)
    with zipfile.ZipFile(MN) as z:
        for n in MN_FILES:
            (dest / n).write_bytes(z.read(n))
    glue = SOURCE.parents[2] / "plugins/asr/mn_adapter.h"
    (dest / "mn_adapter.h").write_bytes(glue.read_bytes())
    with zipfile.ZipFile(SOURCE) as z:
        for n in files:
            (dest / n).write_bytes(z.read(n))
        data, index, meta = (z.read(k) for k in ("wn9_data", "wn9_index", "_MODEL_INFO_"))
    if (len(data), len(index), len(meta)) != (289638, 1200, 44) or "你好小智".encode() not in meta:
        raise ValueError("WakeNet9 依赖与「你好小智」模型不匹配")
    weights = (_array("const uint8_t", "wake_data", data) +
               _array("const uint8_t", "wake_index", index) +
               _array("const uint8_t", "wake_metadata", meta) +
               _array("uint8_t", "wake_description", meta.rstrip(b"\r\n") + b"\0"))
    (dest / "wn_weights.h").write_bytes(weights.encode("ascii"))
    adapter.write_bytes(ADAPTER.encode("ascii"))
    settings = ini.read_text("utf8")
    if "-DCYBERBOX_WAKENET=1" not in settings:
        marker = "-DCYBERBOX_SPEAKER=1"
        if settings.count(marker) != 1:
            raise ValueError("只允许在带扬声器的小智 S3 构建中引入 WakeNet")
        flags = ["-DCYBERBOX_WAKENET=1", "-Ivoicewake", "-Lvoicewake"] + ["-l" + k for k in LIBS]
        ini.write_bytes(settings.replace(marker, marker + "\n    " + "\n    ".join(flags)).encode("utf8"))
    elif "-lesp_audio_processor" not in settings:
        # 允许复用曾经仅装过 WakeNet 的本地构建目录。
        if settings.count("-ldl_lib") != 1:
            raise ValueError("旧唤醒构建缺少唯一的 dl_lib 依赖，请重新生成构建目录")
        ini.write_bytes(settings.replace("-ldl_lib", "-lesp_audio_processor\n    -ldl_lib", 1).encode("utf8"))

    if "-lmultinet5" not in ini.read_text("utf8"):
        settings = ini.read_text("utf8")
        if settings.count("-lwakenet") != 1:
            raise ValueError("构建目录缺少唤醒组件")
        ini.write_bytes(settings.replace("-lwakenet", "-lmultinet5\n    -lwakenet", 1).encode("utf8"))
