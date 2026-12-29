"""将小智扬声器扩展的单声道 WAV 原样打包成 16 kHz PCM16 的只读数组。"""
from array import array
from pathlib import Path
import sys
import wave

# 追加新条目时保持编号，已保存的定时歌单使用编号对应的位。
CLIPS = [
    ("firework", "烟花绽放"), ("party", "生日欢呼和彩炮"), ("bubbles", "鱼缸泡泡"),
    ("farm", "农场咯咯鸡"), ("cat", "猫咪撒娇"), ("dog", "小狗问好"),
    ("meteor", "流星划过"), ("christmas", "圣诞铃铛 · 原创"), ("birthday", "生日快乐 · 音乐盒"),
    ("woodbell", "木鱼与寺钟"), ("orchard", "草原鸟鸣"), ("griddle", "铁板滋响"), ("express", "列车掠过"),
]


def pack(source, dest):
    if dest.is_symlink():
        raise ValueError("声效头文件不能是符号链接")
    data = array("h")
    clips = []
    for key, title in CLIPS:
        with wave.open(str(source / (key + ".wav")), "rb") as inp:
            if inp.getparams()[:3] != (1, 2, 16000) or not 0 < inp.getnframes() <= 16000*30:
                raise ValueError("声效必须为 16 kHz 单声道 16 位 PCM，每条不超过 30 秒")
            samples = array("h", inp.readframes(inp.getnframes()))
            if sys.byteorder != "little":
                samples.byteswap()
            if len(samples) != inp.getnframes() or not any(samples):
                raise ValueError("声效不完整或静音 " + key)
        clips.append('    {"%s",%du,%du},' % (title, len(data), len(samples)))
        data.extend(samples)
    if len(data)*2 > 2*1024*1024:
        raise ValueError("扬声器素材超过 2 MiB 预算")
    with dest.open("w", encoding="utf-8", newline="\n") as f:
        f.write('#pragma once\n#include <stdint.h>\nnamespace soundArt {\n')
        f.write('struct Clip {const char *name;uint32_t offset,frames;};\n')
        f.write('static constexpr Clip clips[]={\n'+'\n'.join(clips)+'\n};\n')
        f.write('constexpr unsigned count=sizeof(clips)/sizeof(Clip);\n')
        f.write('alignas(4) static const int16_t data[]={\n')
        for i in range(0, len(data), 64):
            f.write(','.join(map(str,data[i:i+64]))+',\n')
        f.write('};\n}\n')
    print("扬声器素材 %d 条，%.3f 秒，%d B" % (len(clips), len(data)/16000, len(data)*2), flush=True)
