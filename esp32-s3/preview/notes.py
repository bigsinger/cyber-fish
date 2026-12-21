"""把 preview/notes.cpp 输出的三段 RGB565LE 帧转换为压缩演示。"""
from pathlib import Path
import sys
from PIL import Image

frames = []
with Path(sys.argv[1]).open('rb') as src:
    while True:
        data = src.read(240 * 240 * 2)
        if not data:
            break
        frames.append(Image.frombytes('RGB', (240, 240), data, 'raw', 'BGR;16'))
out = Path(sys.argv[2])
frames[0].save(out, format='WEBP', save_all=True, append_images=frames[1:],
               quality=72, method=4, loop=0, duration=80, minimize_size=True)
print(len(frames), '帧', out.stat().st_size, '字节')
