"""独立校验星海 88 张图。提供 bsc5-orig.json 时另按 HR 星号复算后 64 张。"""
import argparse
import ast
import hashlib
import json
import re
from math import atan2, cos, hypot, radians, sin
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[1] / 'docs/prototype/space.js'
BSC5 = '28cb835cbd2d72ced9ef9d20d9b5d92f05f649dfd39a509b1cf82dbd3c5f2fb9'

# 24～87。星座缩写、拉丁名、点序（HR 号）、连线。留空处重新起笔。
CHARTS = [
    ('Dra', 'Draco', [6705, 6536, 6554, 6688, 6978, 7125, 7310, 7582, 6927, 6636, 6596, 6396, 6132, 5986, 5744, 5291, 4787, 4434], 'abcdaefghijklmnopqr'),
    ('Cam', 'Camelopardalis', [1148, 1542, 1603, 2027, 1751, 1568, 2165], 'abcde cf dg'),
    ('Lyn', 'Lynx', [3705, 3690, 3508, 3275, 3173, 2818, 2560, 2238], 'abcdefgh'),
    ('Per', 'Perseus', [834, 915, 1017, 1122, 1135, 1220, 1228, 1203, 941, 936, 921], 'abcdefgh cijk'),
    ('Lac', 'Lacerta', [8538, 8585, 8572, 8523, 8632, 8579, 8622, 8498], 'abcdefgh'),
    ('CVn', 'Canes Venatici', [5127, 5017, 4915, 4785], 'abcd'),
    ('And', 'Andromeda', [15, 165, 337, 458, 603, 269, 335, 464, 215], 'abcde cfgh bi'),
    ('LMi', 'Leo Minor', [4247, 4100, 3974, 4166, 3800], 'abcda ce'),
    ('Tri', 'Triangulum', [622, 544, 664], 'abca'),
    ('Boo', 'Boötes', [5340, 5506, 5681, 5602, 5435, 5429, 5235, 5478], 'abcdefb ag ah'),
    ('Her', 'Hercules', [6212, 6220, 6418, 6324, 6148, 6095, 6092, 6410, 6406, 6623, 6703, 6779, 6895, 6695, 6588], 'abcda aef bg dhi hjklm cno'),
    ('Vul', 'Vulpecula', [7306, 7405, 7592, 7653, 7744, 7891, 7995], 'abcdefg'),
    ('Com', 'Coma Berenices', [4920, 4983, 4737, 4707], 'abcd'),
    ('Sge', 'Sagitta', [7679, 7635, 7536, 7479, 7488], 'abcd ce'),
    ('Del', 'Delphinus', [7882, 7906, 7948, 7928, 7858, 7852], 'abcdaef'),
    ('Equ', 'Equuleus', [8131, 8097, 8123, 8178], 'abcda'),
    ('Ser', 'Serpens', [5867, 5879, 5933, 5788, 5854, 5892, 5881, 6446, 6561, 6710, 6869, 7141], 'abcadefg hijkl'),
    ('CMi', 'Canis Minor', [2943, 2845, 2854], 'abc'),
    ('Sex', 'Sextans', [3909, 3981, 4119, 4116, 4082], 'abcde'),
    ('Mon', 'Monoceros', [2227, 2356, 2506, 2714, 2970, 3141, 3188, 2298, 2456], 'abcdefg hci'),
    ('Cet', 'Cetus', [911, 896, 813, 804, 779, 681, 539, 402, 334, 74, 188, 509], 'abcda defghijklg'),
    ('Sct', 'Scutum', [7063, 6973, 6930, 7020], 'abcda'),
    ('Oph', 'Ophiuchus', [6556, 6299, 6149, 6056, 6175, 6378, 6603, 6453, 6492], 'abcdefga fhi'),
    ('Hya', 'Hydra', [3410, 3547, 3665, 3845, 3748, 3903, 3994, 4094, 4232, 4450, 4552, 5020, 5287, 5526], 'abcdefghijklmn'),
    ('Eri', 'Eridanus', [1679, 1666, 1463, 1298, 1231, 1136, 874, 919, 1003, 1173, 1464, 1347, 897, 794, 721, 674, 566, 472], 'abcdefghijklmnopqr'),
    ('Crt', 'Crater', [4468, 4402, 4382, 4287, 4343, 4405, 4514, 4567], 'abcdefc fgh'),
    ('Lep', 'Lepus', [1756, 1702, 1865, 1829, 1654, 1705, 1998, 2085, 2155, 2035, 1983], 'abcde fb cghi djk'),
    ('Crv', 'Corvus', [4662, 4757, 4786, 4630, 4623], 'abcda de'),
    ('Pup', 'Puppis', [3192, 3185, 3045, 2996, 2773, 3165, 2878, 2553, 2451], 'abcdefghie'),
    ('Pyx', 'Pyxis', [3438, 3468, 3518, 3628], 'abcd'),
    ('PsA', 'Piscis Austrinus', [8728, 8628, 8386, 8447, 8576, 8695, 8720, 8305, 8326], 'abcdefga dhi'),
    ('For', 'Fornax', [963, 841, 612, 749], 'abcd'),
    ('Scl', 'Sculptor', [497, 280, 105, 35, 8937, 8863, 9016], 'abcdefg'),
    ('Ant', 'Antlia', [4273, 4104, 3947, 3765, 3789], 'abcde'),
    ('Col', 'Columba', [1743, 1862, 1956, 2040, 2106, 2256, 2296, 2120], 'abcdefg dh'),
    ('Cae', 'Caelum', [1652, 1503, 1502, 1443], 'abcd'),
    ('Mic', 'Microscopium', [8135, 8039, 7965, 7943, 8069, 8151], 'abcdef'),
    ('CrA', 'Corona Australis', [7152, 7226, 7254, 7259, 7242, 7188, 7062, 6951], 'abcdefgh'),
    ('Lup', 'Lupus', [5354, 5469, 5571, 5695, 5776, 5948, 5987, 5883, 5646, 5649, 5708], 'abcdefg eh cij dk'),
    ('Gru', 'Grus', [8353, 8411, 8486, 8556, 8636, 8675, 8747, 8425, 8820], 'abcdefg dh ei'),
    ('Cen', 'Centaurus', [5459, 5267, 5231, 5193, 5288, 5440, 5576, 5028, 5132, 4819, 4621, 4467], 'abcde cfg dh cijkl'),
    ('Phe', 'Phoenix', [8949, 25, 99, 322, 429, 555, 440, 338, 191, 125], 'abcdef dghijd'),
    ('Vel', 'Vela', [3207, 3634, 3786, 4216, 3940, 3734, 3485], 'abcdefga'),
    ('Nor', 'Norma', [6072, 6115, 5980, 5962, 6024, 5961], 'abcda aef'),
    ('Tel', 'Telescopium', [6783, 6897, 6905, 7134, 7329, 7510, 7424], 'abcdef dg'),
    ('Ara', 'Ara', [6743, 6585, 6510, 6461, 6285, 6295, 6229, 6500, 6462], 'abcdef eg hid'),
    ('Pic', 'Pictor', [2550, 2020, 2042, 1801], 'abc ad cd'),
    ('Hor', 'Horologium', [1326, 810, 802, 934, 909, 714], 'abcdef'),
    ('Ind', 'Indus', [7869, 8140, 8368, 7986, 8055], 'abcdea'),
    ('Cru', 'Crux', [4763, 4730, 4853, 4656], 'ab cd'),
    ('Car', 'Carina', [2326, 3117, 3307, 3699, 3685, 4037, 4199, 4210], 'abcdefgh'),
    ('Cir', 'Circinus', [5670, 5463, 5704], 'abc'),
    ('Ret', 'Reticulum', [1355, 1247, 1175, 1336], 'abcda'),
    ('Dor', 'Dorado', [1338, 1465, 1674, 1922, 2015, 1744], 'abcdefd'),
    ('Tuc', 'Tucana', [8502, 8848, 126, 77, 9076, 8540, 332], 'abcdefa cg'),
    ('Pav', 'Pavo', [7790, 7913, 7665, 7074, 6582, 6982, 7590, 8181, 7107], 'abcdefgbh if ci'),
    ('TrA', 'Triangulum Australe', [6217, 5897, 5671], 'abca'),
    ('Mus', 'Musca', [4993, 4844, 4671, 4798, 4773, 4923, 4520], 'abcdefb cg'),
    ('Vol', 'Volans', [3615, 3347, 3223, 3460, 2803, 2736, 3024], 'abcda cefgc'),
    ('Hyi', 'Hydrus', [591, 705, 806, 1208, 872, 98], 'abcdef'),
    ('Aps', 'Apus', [5470, 6020, 6163, 6102, 5303], 'abcdb ae'),
    ('Men', 'Mensa', [2261, 1953, 1629, 1677], 'abcd'),
    ('Cha', 'Chamaeleon', [3318, 3502, 3860, 4174, 4583, 4674, 4234], 'abcdef fgc'),
    ('Oct', 'Octans', [8254, 8630, 5339], 'abca'),
]


def vector(star):
    ra = radians(15 * (int(star['RAh']) + int(star['RAm'])/60 + float(star['RAs'])/3600))
    sign = -1 if star['DE-'] == '-' else 1
    dec = radians(sign * (int(star['DEd']) + int(star['DEm'])/60 + int(star['DEs'])/3600))
    return cos(dec)*cos(ra), cos(dec)*sin(ra), sin(dec)


def project(stars):
    # 平均方向作为投影中心。天球从内部观察，赤经向左，北向上。
    vectors = [vector(s) for s in stars]
    x, y, z = map(sum, zip(*vectors))
    ra, dec = atan2(y, x), atan2(z, hypot(x, y))
    xy = []
    for x, y, z in vectors:
        h = x*cos(ra) + y*sin(ra)
        k = 1 + h*cos(dec) + z*sin(dec)
        xy.append(((x*sin(ra) - y*cos(ra))/k, (h*sin(dec) - z*cos(dec))/k))
    left, top = map(min, zip(*xy))
    scale = 254 / max(max(x for x, _ in xy)-left, max(y for _, y in xy)-top)
    bright = min(float(s['Vmag']) for s in stars)
    return [[round((x-left)*scale), round((y-top)*scale),
             max(1, 5-round(1.6*(float(s['Vmag'])-bright)))]
            for (x, y), s in zip(xy, stars)]


def verify(cards, figures):
    if len(cards) != 88 or len(figures) != 88 or len(CHARTS) != 64:
        raise ValueError('请核对卡片、星图和 HR 星号表的数量')
    if any(len({card[i] for card in cards}) != 88 for i in (0, 1)):
        raise ValueError('卡片标题重复')
    total = 0
    for n, (dots, code) in enumerate(figures):
        name, latin, tip = cards[n]
        if not name.endswith('座') or not tip.strip():
            raise ValueError(name + ' 的标题或提示不完整')
        if n >= 24:
            _, expected, ids, path = CHARTS[n-24]
            if latin != expected or len(dots) != len(ids) or code != path:
                raise ValueError(name + ' 与 HR 星号表不符')
        if not (3 <= len(dots) <= 26) or len({(x, y) for x, y, _ in dots}) != len(dots):
            raise ValueError(name + ' 点数异常或位置重合')
        if any(not (0 <= x <= 254 and 0 <= y <= 254 and 1 <= m <= 5) for x, y, m in dots):
            raise ValueError(name + ' 坐标或亮度超限')
        if set(code.replace(' ', '')) != set('abcdefghijklmnopqrstuvwxyz'[:len(dots)]):
            raise ValueError(name + ' 存在越界或遗漏的星点')
        segments = set()
        for part in code.split(' '):
            if len(part) < 2:
                raise ValueError(name + ' 存在孤立的点')
            for a, b in zip(part, part[1:]):
                edge = tuple(sorted((a, b)))
                if a == b or edge in segments:
                    raise ValueError(name + ' 连线重复或长度为零')
                segments.add(edge)
        total += len(segments)
    print('通过 88 张星图、%d 个星点、%d 条连线' % (sum(len(p) for p, _ in figures), total))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('catalogue', nargs='?', type=Path, help='外部星表 bsc5-orig.json 的本地路径')
    args = cli.parse_args()
    js = SOURCE.read_text('utf-8')
    cards = ast.literal_eval(re.search(r'const raw=(\[.*?\]);', js, re.S)[1])
    figures = json.loads(re.search(r'const figures=(\[.*\]);', js)[1])
    verify(cards, figures)
    if args.catalogue is not None:
        raw = args.catalogue.read_bytes()
        if hashlib.sha256(raw).hexdigest() != BSC5:
            raise ValueError('星表版本不符，请检查来源和换行符')
        catalogue = {int(s['HR']): s for s in json.loads(raw) if 'DEd' in s}
        for n, (abbr, name, ids, _) in enumerate(CHARTS, 24):
            stars = [catalogue[i] for i in ids]
            if any(not s['Name'].endswith(abbr) for s in stars):
                raise ValueError(name + ' 存在其他星座的星号')
            if project(stars) != figures[n][0]:
                raise ValueError(name + ' 的坐标或亮度与星表不符')
        print('通过 64 张新增星图的 J2000 星位与相对亮度复算')


if __name__ == '__main__':
    main()
