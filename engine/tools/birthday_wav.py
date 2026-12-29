"""从 1912 年 The Cable Company《Beginners Book of Songs》谱页渲染一遍生日曲。

原谱 https://commons.wikimedia.org/wiki/File:Beginners_Book_Of_Songs.pdf
与板上合成共用校订的音高和起音位置，使用独立的音乐盒音色，保留结尾自然余响。
"""
import math
from pathlib import Path
import re
import struct
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE = 16000
UNIT = 1920  # 四分音符 480 毫秒，速度 125
TAIL = 5120


def score(name):
    text = (ROOT / 'src/soundsynth.h').read_text(encoding='utf-8')
    part = text.split('Note ' + name + '[]={', 1)[1].split('};', 1)[0]
    notes = [(int(t), int(k)) for t, k in re.findall(r'\{(\d+),(\d+)\}', part)]
    assert notes[-1] == (100, 0)
    assert all(a < c and 48 <= b <= 86 for (a, b), (c, _) in zip(notes, notes[1:]))
    return notes


def add_voice(mix, notes, lower=False):
    # 每次击弦独立衰减。高泛音只保留在起音处，避免尾音叠成持续的金属声。
    partials = ((1, 1.0, .37), (2, .27, .17), (3, .08, .09)) if lower else (
        (1, 1.0, .54), (2, .32, .22), (3, .105, .12), (4, .055, .072), (5, .018, .041))
    for (on, key), (end, _) in zip(notes, notes[1:]):
        start = on * UNIT
        pitch = 440.0 * 2 ** ((key - 69) / 12)
        level = (.26 if lower else 1.) * (1.04 if on % 12 == 4 else .95)
        if end - on == 1:
            level *= .76
        hold = (end - on) * UNIT
        length = min(hold + int(RATE * .49), len(mix) - start)
        for harmonic, amplitude, duration in partials:
            omega = 2 * math.pi * pitch * harmonic / RATE
            for n in range(length):
                t = n / RATE
                x = min(1., n / 145, (length - 1 - n) / 1000)
                envelope = x*x*(3 - 2*x)*math.exp(-t / duration)
                mix[start + n] += level * amplitude * math.sin(omega*n) * envelope


def render():
    mix = [0.] * (100 * UNIT + TAIL)
    add_voice(mix, score('birthday'))
    add_voice(mix, score('musicBox'), True)
    # 轻微早期反射，尾部在文件内衰减到零，不添加重复乐句。
    dry = mix[:]
    for delay, gain in ((413, .048), (739, .033), (1321, .020)):
        for i in range(delay, len(mix)):
            mix[i] += dry[i - delay] * gain
    for i in range(TAIL):
        mix[-1 - i] *= .5 - .5*math.cos(math.pi*i/TAIL)
    scale = 18900 / max(map(abs, mix))
    samples = [round(a*scale) for a in mix]
    assert samples[0] == samples[-1] == 0
    return struct.pack('<%dh' % len(samples), *samples)


if __name__ == '__main__':
    destination = ROOT / 'art/speaker/birthday.wav'
    data = render()
    with wave.open(str(destination), 'wb') as out:
        out.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        out.writeframes(data)
    print(destination.name, len(data) / (2 * RATE), '秒，16 kHz，PCM16 单声道')
