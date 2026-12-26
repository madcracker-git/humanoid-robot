"""Makes the clothes for the iPad's screen, 768 x 1024. Needs Python with Pillow; the drawn outfits also need Chrome or Edge.

  python make_clothes.py                    turns every picture in my-clothes into an outfit (png, jpg, webp)
  python make_clothes.py --jersey ASHA 7    adds a jersey with a name and number
  python make_clothes.py --all              draws the ten outfits again
Then run robot-on.sh to put them on the iPad. To take an outfit away, move its file out of the folder clothes.
"""
import os, re, subprocess, sys, tempfile
from PIL import Image, ImageOps
import outfits
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, 'clothes'); W, H = 768, 1024


def qoi(im):
    """Packs a picture without loss, in the simple open format QOI."""
    px, out, seen, last, run = im.convert('RGB').tobytes(), bytearray(b'qoif' + W.to_bytes(4, 'big') + H.to_bytes(4, 'big') + b'\3\0'), [None] * 64, (0, 0, 0), 0
    seen_at = lambda p: (p[0] * 3 + p[1] * 5 + p[2] * 7 + 255 * 11) % 64
    for i in range(0, len(px), 3):
        p = (px[i], px[i + 1], px[i + 2])
        if p == last:
            run += 1
            if run == 62: out.append(0xC0 | 61); run = 0
            continue
        if run: out.append(0xC0 | run - 1); run = 0
        k = seen_at(p)
        if seen[k] == p: out.append(k)
        else:
            seen[k] = p; r, g, b = ((p[j] - last[j] + 128) % 256 - 128 for j in range(3))
            if -2 <= r <= 1 and -2 <= g <= 1 and -2 <= b <= 1: out.append(0x40 | r + 2 << 4 | g + 2 << 2 | b + 2)
            elif -32 <= g <= 31 and -8 <= r - g <= 7 and -8 <= b - g <= 7: out += bytes((0x80 | g + 32, r - g + 8 << 4 | b - g + 8))
            else: out += bytes((0xFE, *p))
        last = p
    if run: out.append(0xC0 | run - 1)
    return bytes(out + b'\0\0\0\0\0\0\0\1')


def save(name, im):
    name = ' '.join(re.sub(r'[^A-Za-z0-9 -]', '', name).split())[:18].strip() or 'Outfit'
    im = ImageOps.exif_transpose(im).convert('RGBA'); im = Image.alpha_composite(Image.new('RGBA', im.size, 'white'), im).convert('RGB')   # see-through parts become white
    im = ImageOps.fit(im, (W, H), Image.LANCZOS)
    olds = [f for f in os.listdir(OUT) if f[3:].lower() == name.lower() + '.qoi']
    n = olds[0][:2] if olds else '%02d' % (max([int(f[:2]) for f in os.listdir(OUT) if f[:2].isdigit()] or [0]) + 1)
    data = qoi(im); open(os.path.join(OUT, '%s %s.qoi' % (n, name)), 'wb').write(data); print('%s %s, %d KB' % (n, name, len(data) // 1024))


def draw(items):
    """Lets the browser draw all outfits side by side, then cuts the picture apart."""
    B = next((p for p in (r'C:\Program Files\Google\Chrome\Application\chrome.exe', r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe', r'C:\Program Files\Microsoft\Edge\Application\msedge.exe') if os.path.exists(p)), None)
    assert B, 'Chrome or Edge is needed to draw outfits'
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t:
        page = os.path.join(t, 'page.html'); png = os.path.join(t, 'page.png')
        frames = []
        for i, (_, body) in enumerate(items):                                 # a file of its own for each, so that their inner names never mix
            open(os.path.join(t, '%d.svg' % i), 'w', encoding='utf-8').write(outfits.svg(body)); frames.append('<img src="%d.svg" width="768" height="1024">' % i)
        open(page, 'w', encoding='utf-8').write('<!doctype html><meta charset="utf-8"><style>body{margin:0;display:flex}img{flex:none}</style>' + ''.join(frames))
        subprocess.run([B, '--headless=new', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1', '--allow-file-access-from-files', '--user-data-dir=' + os.path.join(t, 'p'), '--window-size=%d,%d' % (W * len(items), H),
                        '--screenshot=' + png, 'file:///' + page.replace('\\', '/')], timeout=100, capture_output=True)
        big = Image.open(png).convert('RGB'); assert big.size == (W * len(items), H), big.size
        return [big.crop((W * i, 0, W * (i + 1), H)) for i in range(len(items))]


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True); a = sys.argv[1:]
    if a[:1] == ['--all']:
        for (n, _), im in zip(outfits.ALL, draw([(n, f()) for n, f in outfits.ALL])): save(n, im)
    elif a[:1] == ['--jersey'] and len(a) == 3: save('Jersey ' + a[1], draw([('', outfits.jersey(a[1], a[2]))])[0])
    elif a: print(__doc__)
    else:
        M = os.path.join(HERE, 'my-clothes'); n = 0
        for f in sorted(os.listdir(M)):
            if f.lower().endswith(('.png', '.jpg', '.jpeg', '.webp')): save(os.path.splitext(f)[0], Image.open(os.path.join(M, f))); n += 1
        if not n: print('Put pictures into', M)
