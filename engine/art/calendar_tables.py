"""按北京时间生成 2020–2050 公历对应的农历月首和节气日期。
仅重新生成年历时需要 lunar_python==1.4.8、Pillow 及 Noto Sans SC。
"""
import argparse
from datetime import date
from pathlib import Path

from lunar_python import Solar, LunarYear
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parents[1] / "plugins/calendar/tables.h"
TERMS = "小寒 大寒 立春 雨水 惊蛰 春分 清明 谷雨 立夏 小满 芒种 夏至 小暑 大暑 立秋 处暑 白露 秋分 寒露 霜降 立冬 小雪 大雪 冬至".split()
CHARS = "0123456789-./ :?正二三四五六七八九十冬腊初一廿三闰农历月日今提醒节气假期放休补班上工作元旦春春节清明劳动端午中秋国庆节调国定纪念活动"
EPOCH = date(1970, 1, 1)


def glyph(ch, font):
    image = Image.new("L", (16, 16))
    d = ImageDraw.Draw(image)
    x0, y0, x1, y1 = d.textbbox((0, 0), ch, font=font)
    d.text(((16-x0-x1)//2, (16-y0-y1)//2), ch, font=font, fill=255)
    bits = image.point(lambda x: 255 if x >= 77 else 0, '1').tobytes()
    return '{%d,{%s}},' % (ord(ch), ','.join(str(b) for b in bits))


def build(font):
    months = {}
    terms = []
    for year in range(2020, 2051):
        for month in LunarYear.fromYear(year).getMonths():
            first = date.fromisoformat(Solar.fromJulianDay(month.getFirstJulianDay()).toYmd())
            months[(first-EPOCH).days] = month.getMonth()
        dates = Solar.fromYmd(year, 6, 1).getLunar().getJieQiTable()
        row = []
        for i, name in enumerate(TERMS):
            solar = dates[name if i < 23 else 'DONG_ZHI']
            assert solar.getYear() == year and solar.getMonth() == i//2+1
            row.append(str(solar.getDay()))
        terms.append('{' + ','.join(row) + '},')
    starts = sorted(months)
    assert all(b-a in (29, 30) for a, b in zip(starts, starts[1:]))
    assert starts[0] <= (date(2020, 1, 1)-EPOCH).days and starts[-1]+29 >= (date(2050, 12, 31)-EPOCH).days
    # 常量跟随日历插件打包。主程序不包含日历字库及月首表。
    lines = ['// 由 engine/art/calendar_tables.py 生成。数字为月首距 1970-01-01 的天数及农历月号，负数为闰月。',
             '#pragma once', 'static const Month starts[] CAL_DATA={']
    lines += ['{%d,%d},' % (k, months[k]) for k in starts]
    lines += ['};', 'static const uint8_t terms[][24] CAL_DATA={'] + terms + ['};']
    lines += ['static const Glyph font[] CAL_DATA={']
    lines += [glyph(c, font) for c in sorted(set(CHARS+''.join(TERMS)))]
    lines += ['};', '']
    OUT.write_bytes('\n'.join(lines).encode())


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--font', default='C:/Windows/Fonts/NotoSansSC-VF.ttf')
    build(ImageFont.truetype(parser.parse_args().font, 15))
