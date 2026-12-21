"""Pack FuBoTV 2.7 aquarium backgrounds for the S3 display and browser.

Usage: python art/pack-themes.py [path-to-Assets]
Dependencies: Pillow, littlefs-python. Only source data is read. The source
LittleFS is mounted in a private RAM buffer, never on the device.
"""
from argparse import ArgumentParser
from array import array
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import sys

from littlefs import LittleFS, UserContext
from PIL import Image


ROOT = Path(__file__).resolve().parents[1]
PIXEL_IDS = (0, 1, 2, 4, 5, 6, 7, 8, 9)  # Slot 3 contains the pet sprites.
PHOTO_IDS = tuple(range(23, 32))
SIZE = (240, 240)


def find_assets():
    options=[ROOT.parent / '赛博鱼缸资料',ROOT.parents[1] / '赛博鱼缸' / '赛博鱼缸资料']
    matches=[f for folder in options for f in folder.rglob('Assets/images/aquarium/littlefs.bin')]
    if len(matches) != 1:
        raise SystemExit('Pass the FuBoTV 2.7 Assets directory as the first argument.')
    return matches[0].parents[2]


def tft_bytes(image, pixel):
    """Use integer 2x replication for pixel art and area filtering for photos."""
    if image.size != SIZE:
        image = image.resize(SIZE, Image.Resampling.NEAREST if pixel else Image.Resampling.LANCZOS)
    packed = array('H', (((r & 248) << 8) | ((g & 252) << 3) | (b >> 3)
                         for r, g, b in image.convert('RGB').getdata()))
    if sys.byteorder != 'little':
        packed.byteswap()
    return packed.tobytes()


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('assets', type=Path, nargs='?')
    assets = parser.parse_args().assets or find_assets()
    source = (assets / 'images/aquarium/littlefs.bin').read_bytes()
    if len(source) != 8192 * 381:
        raise SystemExit('Unexpected LittleFS size for this asset pack.')
    image_fs = LittleFS(context=UserContext(buffer=bytearray(source)), block_size=8192,
                        block_count=381, name_max=32, mount=False)
    image_fs.mount()
    previews = {}
    data = bytearray()
    try:
        for prefix, suffix, ids in [('p', 'png', PIXEL_IDS), ('r', 'webp', PHOTO_IDS)]:
            for index, slot in enumerate(ids):
                with image_fs.open('/fish-ui-' + str(slot), 'rb') as fp:
                    raw = fp.read()
                previews[f'{prefix}{index}.{suffix}'] = raw  # Preserve original bytes.
                with Image.open(BytesIO(raw)) as original:
                    pixels = prefix == 'p'
                    expected = (120, 120) if pixels else (320, 320)
                    if original.size != expected or original.format.lower() != suffix:
                        raise ValueError(f'Unexpected image in slot {slot}')
                    if not pixels and index < 3:
                        # Use the vendor's native 240px originals for the three
                        # photographic environments already on this display.
                        with Image.open(assets / f'screens/aquarium/real-scene-{index}.png') as photo:
                            if photo.size != SIZE:
                                raise ValueError('Unexpected photo size')
                            data.extend(tft_bytes(photo, False))
                    else:
                        data.extend(tft_bytes(original, pixels))
    finally:
        image_fs.unmount()

    if len(data) != 18 * SIZE[0] * SIZE[1] * 2:
        raise ValueError('Invalid RGB565 pack')
    out = ROOT / 'web/themes'
    out.mkdir(parents=True, exist_ok=True)
    for name, raw in previews.items():
        (out / name).write_bytes(raw)
    (ROOT / 'art/themes.bin').write_bytes(data)
    print('themes.bin', len(data), 'bytes, sha256', sha256(data).hexdigest())
    print(len(previews), 'web previews,', sum(map(len, previews.values())), 'bytes')


if __name__ == '__main__':
    main()
