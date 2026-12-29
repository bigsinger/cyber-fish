"""仅给有扬声器的 S3 构建副本准备乐鑫官方 Opus 编解码组件。"""
import hashlib
import io
import os
from pathlib import Path
from urllib.request import urlopen
from zipfile import ZipFile

VERSION = "2.7.0"
ARCHIVE = f"espressif__esp_audio_codec-v{VERSION}.zip"
URL = f"https://components-file.espressif.com/components/espressif/esp_audio_codec/{VERSION}/{ARCHIVE}"
DIGEST = "359981fbfc8b7d46c987582dd25e8b3680576f6b079261f997ab57773afdc529"
FILES = (
    "LICENSE", "include/esp_audio_types.h", "include/encoder/esp_audio_enc.h",
    "include/decoder/esp_audio_dec.h", "include/decoder/esp_audio_dec_reg.h",
    "include/encoder/impl/esp_opus_enc.h", "include/decoder/impl/esp_opus_dec.h",
    "lib/esp32s3/libesp_audio_codec.a",
)


def prepare(work):
    """首轮检查官网下载包或指定的本地压缩包。后续构建复用已校验的工作副本缓存。"""
    work = Path(work).resolve()
    out = work / "voice-codec"
    if out.resolve() != out:
        raise ValueError("语音依赖目录不能是链接")
    out.mkdir(exist_ok=True)
    cache = out / ARCHIVE
    override = os.environ.get("CYBERBOX_AUDIO_CODEC_ZIP")
    if override:
        data = Path(override).read_bytes()
    elif cache.is_file():
        data = cache.read_bytes()
    else:
        with urlopen(URL, timeout=60) as response:
            data = response.read(24 * 1024 * 1024)
    if hashlib.sha256(data).hexdigest() != DIGEST:
        raise ValueError(f"语音组件校验失败，请检查 {override or cache}，或从 {URL} 重新下载")
    if cache.is_symlink():
        raise ValueError("语音依赖缓存不能是链接")
    if not cache.exists():
        cache.write_bytes(data)
    with ZipFile(io.BytesIO(data)) as archive:
        for name in FILES:
            target = out / name
            if target.resolve() != target:
                raise ValueError("语音依赖路径不能是链接")
            target.parent.mkdir(parents=True, exist_ok=True)
            payload = archive.read(name)
            if not target.is_file() or target.read_bytes() != payload:
                target.write_bytes(payload)
    ini = work / "platformio.ini"
    text = ini.read_text(encoding="utf-8")
    if "-lesp_audio_codec" not in text:
        flags = ["-Ivoice-codec/include", "-Ivoice-codec/include/encoder",
                 "-Ivoice-codec/include/decoder", "-Lvoice-codec/lib/esp32s3",
                 "-lesp_audio_codec"]
        if "build_flags =" not in text:
            raise ValueError("找不到 PlatformIO 的 build_flags")
        ini.write_bytes(text.replace("build_flags =", "build_flags =\n    " +
                                     "\n    ".join(flags), 1).encode("utf-8"))
