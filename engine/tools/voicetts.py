"""仅为小智 S3 带喇叭版本链接离线中文播报。语音数据映射到应用只读区。"""
from pathlib import Path
from struct import unpack_from
from zipfile import ZipFile

SOURCE = Path(__file__).resolve().parents[1] / "third_party/esp-tts/xiaole-s3.zip"
FILES = ("libesp_tts_chinese.a", "libxiaole.a", "esp_tts.h", "esp_tts_voice.h",
         "esp_tts_voice_xiaole.h", "xiaole-8850.dat")


def prepare(work):
    work = Path(work).resolve()
    dest = work / "voicetts"
    source = work / "src/voice_zh.S"
    ini = work / "platformio.ini"
    for p in [dest, source, ini] + [dest / n for n in FILES]:
        if p.is_symlink() or work not in p.resolve().parents:
            raise ValueError("离线语音构建位置超出工作目录")
    dest.mkdir(exist_ok=True)
    with ZipFile(SOURCE) as archive:
        for name in FILES:
            p = dest / name
            data = archive.read(name)
            if name.endswith(".dat"):
                _check(data)
            # 音节名是字符串指针。丢掉重定位后链接器仍会成功，但表里只有节内偏移。
            if name == "libxiaole.a" and b".rela.rodata.xiaole_sylls\0" not in data:
                raise ValueError("小乐音节指针表缺少链接重定位记录")
            if not p.exists() or data != p.read_bytes():
                p.write_bytes(data)
    source.write_bytes(b'.section .rodata.cyberbox_xiaole,"a",@progbits\n'
                       b'.balign 16\n.global cyberbox_xiaole\ncyberbox_xiaole:\n'
                       b'.incbin "voicetts/xiaole-8850.dat"\n.balign 16\n')
    text = ini.read_text("utf8")
    if "-DCYBERBOX_LOCAL_TTS=1" not in text:
        marker = "-DCYBERBOX_SPEAKER=1"
        if text.count(marker) != 1:
            raise ValueError("仅支持带扬声器的小智 S3")
        flags = ["-DCYBERBOX_LOCAL_TTS=1", "-Ivoicetts", "-Lvoicetts",
                 "-lesp_tts_chinese", "-lxiaole"]
        ini.write_bytes(text.replace(marker, marker + "\n    " + "\n    ".join(flags)).encode("utf8"))


def _check(data):
    if len(data) != 1312069 or data[:15] != b"xiaole_20220719":
        raise ValueError("小乐语音数据版本不匹配")
    base = 40 + unpack_from("<I", data, 36)[0]
    positions = unpack_from("<1750I", data, 40)
    if base != 171640 or positions[0] or base + positions[-1] != len(data):
        raise ValueError("小乐音节索引不匹配")
    for a, b in zip(positions, positions[1:]):
        part = data[base+a:base+b]
        if (len(part) <= 9 or part[:9] != b"#!AMR-WB\n" or (len(part)-9) % 24
                or any(t != 12 for t in part[9::24])):
            raise ValueError("小乐 AMR-WB 音节格式异常")
