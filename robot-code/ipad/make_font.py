"""Turns the free DejaVu Sans font into font.h:  python make_font.py REGULAR.ttf BOLD.ttf"""
import sys
from PIL import Image, ImageDraw, ImageFont
CH = [chr(c) for c in range(32, 127)] + ['°']
out = ['// Made by make_font.py from DejaVu Sans (free licence, dejavu-fonts.github.io). Character 127 is the degree sign.',
       '#pragma once', '#include <stdint.h>', 'struct Glyph { uint16_t at; uint8_t w, h, adv; int8_t x, y; };', 'struct Font { int size; const Glyph *g; const uint8_t *px; };']
names = []
for name, path, size in (('SMALL', 1, 23), ('TEXT', 1, 28), ('BOLD', 2, 30), ('BIG', 2, 46)):
    f = ImageFont.truetype(sys.argv[path], size); px, g = bytearray(), []
    for c in CH:
        x0, y0, x1, y1 = f.getbbox(c); w, h = max(0, x1 - x0), max(0, y1 - y0)
        im = Image.new('L', (max(1, w), max(1, h))); ImageDraw.Draw(im).text((-x0, -y0), c, 255, font=f)
        d = im.tobytes() if w and h else b''
        d4 = bytes((d[i] >> 4) << 4 | ((d[i + 1] >> 4) if i + 1 < len(d) else 0) for i in range(0, len(d), 2))
        g.append('{%d,%d,%d,%d,%d,%d}' % (len(px), w, h, round(f.getlength(c)), x0, y0)); px += d4
    assert len(px) < 65536
    out.append('static const uint8_t %s_px[] = {%s};' % (name, ','.join(map(str, px))))
    out.append('static const Glyph %s_g[] = {%s};' % (name, ','.join(g)))
    out.append('static const Font %s = {%d, %s_g, %s_px};' % (name, size, name, name))
open('font.h', 'w', newline='\n').write('\n'.join(out) + '\n')
