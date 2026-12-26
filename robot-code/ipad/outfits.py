"""The ten outfits, drawn as SVG, 768 x 1024. Original designs, no brands. Used by make_clothes.py."""
import html
from math import sin, pi

DEFS = '''<defs>
<linearGradient id="side" x1="0" x2="1"><stop offset="0" stop-color="#000" stop-opacity=".42"/><stop offset=".2" stop-color="#000" stop-opacity=".06"/><stop offset=".45" stop-color="#fff" stop-opacity=".07"/><stop offset=".8" stop-color="#000" stop-opacity=".06"/><stop offset="1" stop-color="#000" stop-opacity=".42"/></linearGradient>
<linearGradient id="down" x1="0" x2="0" y1="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".08"/><stop offset=".6" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".22"/></linearGradient>
<filter id="cloth" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".9" numOctaves="2" seed="4"/><feColorMatrix values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  .5 .5 0 0 -.42"/></filter>
<filter id="folds" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".011 .0022" numOctaves="2" seed="9"/><feColorMatrix values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  1.7 0 0 0 -.78"/></filter>
<filter id="soft"><feGaussianBlur stdDeviation="9"/></filter><filter id="soft3"><feGaussianBlur stdDeviation="3"/></filter>
<filter id="drop" x="-20%" y="-20%" width="140%" height="140%"><feDropShadow dx="0" dy="5" stdDeviation="6" flood-opacity=".45"/></filter>
<radialGradient id="metal" cx=".35" cy=".3"><stop offset="0" stop-color="#fff"/><stop offset=".5" stop-color="#c9ced3"/><stop offset="1" stop-color="#6d757c"/></radialGradient>
<radialGradient id="gold" cx=".35" cy=".3"><stop offset="0" stop-color="#fff3c4"/><stop offset=".5" stop-color="#e2b64c"/><stop offset="1" stop-color="#8a621a"/></radialGradient></defs>'''


def shade(noise=.35, folds=.55):
    return (f'<rect width="768" height="1024" filter="url(#folds)" opacity="{folds}"/><rect width="768" height="1024" filter="url(#cloth)" opacity="{noise}"/>'
            '<rect width="768" height="1024" fill="url(#down)"/><rect width="768" height="1024" fill="url(#side)"/>')


def button(x, y, r=15, fill='url(#metal)', holes=True):
    h = ''.join(f'<circle cx="{x + a * r * .3}" cy="{y + b * r * .3}" r="{r * .12}" fill="#0008"/>' for a in (-1, 1) for b in (-1, 1)) if holes else ''
    return f'<g filter="url(#drop)"><circle cx="{x}" cy="{y}" r="{r}" fill="{fill}"/><circle cx="{x}" cy="{y}" r="{r * .72}" fill="none" stroke="#0004" stroke-width="2"/>{h}</g>'


def stitch(d, c='#fff', w=3, o=.55, dash='11 7'):
    return f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}" stroke-dasharray="{dash}" opacity="{o}"/>'


def base(c):
    return f'<rect width="768" height="1024" fill="{c}"/>'


def hoodie():
    return base('#e0702e') + shade() + '''
<path d="M150 0C170 150 280 235 384 250C488 235 598 150 618 0H512C500 90 450 140 384 152C318 140 268 90 256 0Z" fill="#c95c1f" filter="url(#drop)"/>
<path d="M256 0C268 90 318 140 384 152C450 140 500 90 512 0Z" fill="#5a2608"/><path d="M256 0C268 90 318 140 384 152C450 140 500 90 512 0" fill="none" stroke="#a5470f" stroke-width="7"/>
<g filter="url(#drop)"><path d="M322 196C314 280 326 330 312 420" stroke="#f6efe4" stroke-width="13" fill="none" stroke-linecap="round"/><path d="M446 196C456 270 442 320 458 392" stroke="#f6efe4" stroke-width="13" fill="none" stroke-linecap="round"/>
<rect x="303" y="414" width="18" height="38" rx="5" fill="#8b929a"/><rect x="449" y="386" width="18" height="38" rx="5" fill="#8b929a"/><circle cx="322" cy="196" r="13" fill="url(#metal)"/><circle cx="446" cy="196" r="13" fill="url(#metal)"/></g>
<path d="M196 640H572L664 800V900H104V800Z" fill="#d2651f" filter="url(#drop)"/>''' + stitch('M206 654H562L650 806V888H118V806Z') + '''
<rect y="944" width="768" height="80" fill="#b9521a"/>''' + ''.join(f'<path d="M{x} 946V1024" stroke="#0003" stroke-width="5"/>' for x in range(8, 768, 16)) + '<rect y="940" width="768" height="7" fill="#0003"/>'


def suit():
    return base('#f4f5f7') + shade(.15, .1) + '''
<path d="M230 0L384 150L300 236L176 0Z" fill="#fff" filter="url(#drop)"/><path d="M538 0L384 150L468 236L592 0Z" fill="#fff" filter="url(#drop)"/>
<g filter="url(#drop)"><path d="M352 130H416L432 190H336Z" fill="#8e1f33"/><path d="M340 190H428L462 610L384 690L306 610Z" fill="#a3243c"/></g><clipPath id="tie"><path d="M340 190H428L462 610L384 690L306 610Z"/></clipPath><g clip-path="url(#tie)">''' + ''.join(f'<path d="M{316 - i} {250 + i * 62}L{452 + i} {190 + i * 62}" stroke="#e9c46a" stroke-width="7" opacity=".8"/>' for i in range(8)) + '''</g>
<path d="M0 0H176L384 740V1024H0Z" fill="#1d2b46" filter="url(#drop)"/><path d="M768 0H592L384 740V1024H768Z" fill="#1d2b46" filter="url(#drop)"/>
<path d="M176 0L384 740L300 560L88 330L150 268L92 214L120 0Z" fill="#26375a" filter="url(#drop)"/><path d="M592 0L384 740L468 560L680 330L618 268L676 214L648 0Z" fill="#26375a" filter="url(#drop)"/>
<path d="M384 740V1024" stroke="#0b1324" stroke-width="5"/><path d="M540 470H680V486H540Z" fill="#162238"/><path d="M552 472L574 410L600 452L628 398L664 472Z" fill="#fff" filter="url(#drop)"/>
<path d="M70 860L250 836V862L70 886Z M698 860L518 836V862L698 886Z" fill="#26375a" filter="url(#drop)"/>''' + button(352, 800, 17, '#2f4470') + button(352, 930, 17, '#2f4470') + \
        '<rect width="768" height="1024" fill="url(#side)"/><rect width="768" height="1024" filter="url(#cloth)" opacity=".4"/>'


def stripes():
    return base('#f7f3ea') + ''.join(f'<rect y="{y}" width="768" height="44" fill="#1f5f8b"/>' for y in range(236, 1024, 100)) + shade(.35, .2) + '''
<path d="M206 0C222 120 300 176 384 176C468 176 546 120 562 0H508C498 78 446 122 384 122C322 122 270 78 260 0Z" fill="#1f5f8b" filter="url(#drop)"/><path d="M260 0C270 78 322 122 384 122C446 122 498 78 508 0Z" fill="#c9c2b2"/>
''' + stitch('M194 0C212 130 296 190 384 190C472 190 556 130 574 0', '#1f5f8b', 3, .5) + '''
<path d="M500 330H664V470L582 520L500 470Z" fill="#f7f3ea" filter="url(#drop)"/>''' + stitch('M510 342H654V464L582 508L510 464Z', '#1f5f8b', 3, .8) + \
        '<g transform="translate(582 418)"><path d="M0 -40V34M-30 6C-26 30 -8 36 0 36C8 36 26 30 30 6M-18 -20H18" stroke="#1f5f8b" stroke-width="9" fill="none" stroke-linecap="round"/><circle cy="-46" r="9" fill="none" stroke="#1f5f8b" stroke-width="7"/></g>' + stitch('M0 996H768', '#1f5f8b', 3, .5)


def kurta():
    motif = lambda x, y, s=1: f'<g transform="translate({x} {y}) scale({s})">' + ''.join(f'<ellipse cy="-15" rx="6" ry="13" transform="rotate({a})" fill="#f0c75e"/>' for a in range(0, 360, 45)) + '<circle r="7" fill="#b3261e"/><circle r="3" fill="#ffeab0"/></g>'
    small = ''.join(f'<g transform="translate({x + (60 if r % 2 else 0)} {y})" opacity=".75"><circle r="4" fill="#f0c75e"/><path d="M0 -13V-7M0 7V13M-13 0H-7M7 0H13" stroke="#f0c75e" stroke-width="3" stroke-linecap="round"/></g>'
                    for r, y in enumerate(range(130, 1000, 76)) for x in range(36, 768, 120) if not 270 < x + (60 if r % 2 else 0) < 498)
    edge = ''.join(f'<path d="M{x} {y}q14 -15 0 -30q-14 15 0 30" fill="#f0c75e"/>' for y in range(150, 730, 40) for x in (312, 456))
    return base('#7a1330') + shade(.4, .6) + small + '''<path d="M282 90H486V716L384 780L282 716Z" fill="#8f1a3b" filter="url(#drop)"/><path d="M294 102H474V708L384 764L294 708Z" fill="none" stroke="#e2b64c" stroke-width="5"/><path d="M340 120V720M428 120V720" stroke="#e2b64c" stroke-width="3"/>''' + edge + \
        '''<path d="M200 0C214 74 300 112 372 116V0Z M568 0C554 74 468 112 396 116V0Z" fill="#8f1a3b" stroke="#e2b64c" stroke-width="6" filter="url(#drop)"/><path d="M372 116V0H396V116Z" fill="#3d0716"/>''' + \
        ''.join(motif(x, 44, .8) for x in (262, 320, 448, 506)) + ''.join(button(384, y, 14, 'url(#gold)', False) for y in range(170, 700, 88)) + '<path d="M0 960H768M0 1004H768" stroke="#e2b64c" stroke-width="5"/>' + ''.join(motif(x, 982, .62) for x in range(24, 768, 48)) + '<rect width="768" height="1024" fill="url(#side)" opacity=".6"/>'


def jersey(name='ROBO', number='1'):
    name = html.escape(name.upper()[:12]); number = html.escape(str(number)[:3])
    return base('#0f8a5f') + '<path d="M0 420L768 240V330L0 510Z" fill="#fff"/><path d="M0 530L768 350V384L0 564Z" fill="#f4c430"/>' + shade(.2, .5) + \
        ''.join(f'<circle cx="{x + (9 if (y // 16) % 2 else 0)}" cy="{y}" r="2.2" fill="#0003"/>' for y in range(0, 1024, 16) for x in range(0, 768, 18)) + '''
<path d="M214 0L384 236L554 0H494L384 158L274 0Z" fill="#f4c430" filter="url(#drop)"/><path d="M274 0L384 158L494 0Z" fill="#075038"/>''' + \
        f'<g text-anchor="middle" font-family="Arial Black,Arial,sans-serif" font-weight="900" filter="url(#drop)"><text x="384" y="900" font-size="{330 if len(number) < 3 else 250}" fill="#fff" stroke="#075038" stroke-width="10" paint-order="stroke">{number}</text><text x="384" y="610" font-size="{min(92, int(860 / max(1, len(name))))}" fill="#fff" stroke="#075038" stroke-width="7" paint-order="stroke" letter-spacing="4">{name}</text></g><rect width="768" height="1024" fill="url(#side)" opacity=".7"/>'


def doctor():
    return base('#5fb7c4') + shade(.3, .5) + '<path d="M250 0L384 210L518 0Z" fill="#2c6b78"/><path d="M216 0L384 262L552 0H518L384 210L250 0Z" fill="#4fa6b4" filter="url(#drop)"/>' + '''
<path d="M0 0H190L330 520L330 1024H0Z" fill="#fbfcfd" filter="url(#drop)"/><path d="M768 0H578L438 520V1024H768Z" fill="#fbfcfd" filter="url(#drop)"/>
<path d="M190 0L330 520L120 330L172 270L110 226L128 0Z" fill="#fff" stroke="#d3dade" stroke-width="3" filter="url(#drop)"/><path d="M578 0L438 520L648 330L596 270L658 226L640 0Z" fill="#fff" stroke="#d3dade" stroke-width="3" filter="url(#drop)"/>
<path d="M524 500H700V690Q612 716 524 690Z" fill="#fff" stroke="#cbd3d8" stroke-width="4" filter="url(#drop)"/><rect x="566" y="450" width="15" height="110" rx="6" fill="#c0392b"/><rect x="594" y="462" width="15" height="100" rx="6" fill="#23527c"/>
<g filter="url(#drop)"><rect x="84" y="520" width="170" height="104" rx="12" fill="#fff" stroke="#2c6b78" stroke-width="5"/><path d="M136 594C96 566 112 540 136 558C160 540 176 566 136 594Z" fill="#d8493a"/><path d="M182 556h54M182 574h54M182 592h34" stroke="#90a4ae" stroke-width="7"/></g>
<g fill="none" filter="url(#drop)"><path d="M232 0C226 200 262 330 384 350C506 330 542 200 536 0" stroke="#30383d" stroke-width="17"/><path d="M384 350C384 450 300 470 312 610" stroke="#30383d" stroke-width="17"/></g><g filter="url(#drop)"><circle cx="314" cy="650" r="50" fill="url(#metal)"/><circle cx="314" cy="650" r="33" fill="#30383d"/></g>
<path d="M60 800H262V1024H60Z M506 800H708V1024H506Z" fill="#fff" stroke="#cbd3d8" stroke-width="4"/>''' + button(462, 760, 13, '#dfe5e8') + button(462, 900, 13, '#dfe5e8') + '<rect width="768" height="1024" fill="url(#side)" opacity=".55"/>'


def denim():
    pocket = lambda x: f'<g filter="url(#drop)"><path d="M{x} 380H{x + 190}V590L{x + 95} 630L{x} 590Z" fill="#3a6a9c"/><path d="M{x - 6} 360H{x + 196}V420L{x + 95} 456L{x - 6} 420Z" fill="#4577ab"/></g>' + stitch(f'M{x + 8} 440V584L{x + 95} 620L{x + 182} 584V440', '#e8a84c', 4, .95, '12 6') + stitch(f'M{x + 3} 370H{x + 187}V414L{x + 95} 446L{x + 3} 414Z', '#e8a84c', 4, .95, '12 6') + button(x + 95, 424, 13, 'url(#gold)', False)
    twill = ''.join(f'<path d="M{x} 0l-300 1024" stroke="#fff" stroke-width="1.6" opacity=".10"/>' for x in range(0, 1080, 9))
    return base('#f2f2ee') + shade(.3, .12) + '<path d="M0 0H250L352 300V1024H0Z M768 0H518L416 300V1024H768Z" fill="#3f71a5" filter="url(#drop)"/>' + f'<g>{twill}</g>' + \
        '<path d="M250 0L352 300L150 236L112 0Z M518 0L416 300L618 236L656 0Z" fill="#4c80b6" filter="url(#drop)"/>' + stitch('M242 20L334 282L160 226L126 10', '#e8a84c', 4, .95, '12 6') + stitch('M526 20L434 282L608 226L642 10', '#e8a84c', 4, .95, '12 6') + \
        '<path d="M306 296V1024M462 296V1024" stroke="#2c5480" stroke-width="4"/>' + stitch('M296 300V1024M472 300V1024M344 310V1024M424 310V1024', '#e8a84c', 4, .9, '12 6') + pocket(60) + pocket(518) + ''.join(button(328, y, 14, 'url(#gold)', False) for y in range(380, 960, 130)) + \
        '<path d="M0 330H300M468 330H768" stroke="#2c5480" stroke-width="5"/><path d="M0 940H352V1024H0Z M416 940H768V1024H416Z" fill="#37669a"/>' + stitch('M0 952H346M422 952H768M0 1010H346M422 1010H768', '#e8a84c', 4, .9, '12 6') + shade(.4, .5)


def space():
    lights = ''.join(f'<circle cx="{x}" cy="{y}" r="14" fill="{c}" filter="url(#soft3)" opacity=".8"/><circle cx="{x}" cy="{y}" r="11" fill="{c}"/>' for x, y, c in ((286, 520, '#ff5a4d'), (336, 520, '#ffc83d'), (386, 520, '#5be08a'), (436, 520, '#4db8ff')))
    return base('#eceff2') + ''.join(f'<rect y="{y}" width="768" height="8" fill="#0002" filter="url(#soft3)"/>' for y in range(210, 1024, 118)) + shade(.25, .16) + '''
<ellipse cx="384" cy="-20" rx="300" ry="150" fill="#aab3bb" filter="url(#drop)"/><ellipse cx="384" cy="-26" rx="262" ry="122" fill="#6b7680"/><ellipse cx="384" cy="-34" rx="226" ry="98" fill="#2a333b"/>''' + ''.join(button(384 + 280 * sin(a), 14 + 104 * abs(sin(pi / 2 - a)), 11, 'url(#metal)', False) for a in (-1.1, -.7, -.25, .25, .7, 1.1)) + '''
<path d="M0 250L150 330V1024H96V372L0 320Z M768 250L618 330V1024H672V372L768 320Z" fill="#e4572e" filter="url(#drop)"/>
<g filter="url(#drop)"><rect x="206" y="380" width="356" height="330" rx="34" fill="#cfd6dc"/><rect x="206" y="380" width="356" height="330" rx="34" fill="none" stroke="#8b97a1" stroke-width="6"/><rect x="240" y="412" width="288" height="66" rx="12" fill="#12252f"/></g><path d="M252 446H320L336 424L356 470L374 436L388 446H516" stroke="#5be08a" stroke-width="5" fill="none"/>''' + lights + '''
<rect x="476" y="502" width="52" height="36" rx="8" fill="#e4572e"/><g filter="url(#drop)"><circle cx="296" cy="626" r="48" fill="url(#metal)"/><circle cx="296" cy="626" r="28" fill="#2a333b"/><path d="M296 626L316 604" stroke="#fff" stroke-width="6"/></g><g filter="url(#drop)"><rect x="388" y="580" width="130" height="92" rx="14" fill="#a9b4bd"/><path d="M408 604H498M408 626H498M408 648H498" stroke="#59646d" stroke-width="8"/></g>
<path d="M210 670C90 700 60 820 150 1024" stroke="#8b97a1" stroke-width="42" fill="none"/><path d="M210 670C90 700 60 820 150 1024" stroke="#d9dfe4" stroke-width="42" fill="none" stroke-dasharray="9 9"/>
<g transform="translate(384 850)" filter="url(#drop)"><circle r="82" fill="#1c2f55"/><circle r="82" fill="none" stroke="#f4c430" stroke-width="7"/><circle cx="8" cy="6" r="34" fill="#e4a03b"/><ellipse cx="8" cy="6" rx="62" ry="15" fill="none" stroke="#fff" stroke-width="7" transform="rotate(-20)"/><circle cx="-44" cy="-36" r="4" fill="#fff"/><circle cx="40" cy="-50" r="5" fill="#fff"/><circle cx="-34" cy="46" r="3" fill="#fff"/></g><rect width="768" height="1024" fill="url(#side)" opacity=".5"/>'''


def chef():
    return base('#f6f4ee') + '''<path d="M-20 -20H200C240 90 330 120 420 130L560 330V1044H-20Z" fill="#fbfaf6" stroke="#dad6cb" stroke-width="4" filter="url(#drop)"/>''' + shade(.2, .1) + '''
<path d="M196 0C214 78 300 128 392 132L384 60L262 0Z M572 0C554 78 480 122 408 132L384 60L506 0Z" fill="#fffefb" stroke="#c8372d" stroke-width="6" filter="url(#drop)"/>
<g filter="url(#drop)"><path d="M214 0H554L470 150L384 196L298 150Z" fill="#c8372d"/><path d="M350 150L304 300L384 268L464 300L418 150Z" fill="#b02c23"/><rect x="342" y="128" width="84" height="52" rx="18" fill="#d9463b"/></g>''' + ''.join(button(x, y, 19, '#23282c') for y in range(370, 900, 116) for x in (276, 500)) + \
        stitch('M560 330V1024', '#c8372d', 4, .7) + '''<g filter="url(#drop)"><path d="M0 912H768V1024H0Z" fill="#2f3a40"/></g><path d="M0 930H768" stroke="#fff" opacity=".35" stroke-width="3"/><g filter="url(#drop)" transform="translate(150 480)"><path d="M-34 24V-4C-62 -8 -58 -48 -26 -44C-16 -70 18 -70 28 -44C60 -48 62 -8 34 -4V24Z" fill="#fff" stroke="#c8372d" stroke-width="6"/><path d="M-34 8H34" stroke="#c8372d" stroke-width="5"/></g>'''


def sweater():
    knit = ''.join(f'<path d="M{x} {y}l8 11l8 -11" />' for y in range(0, 1040, 13) for x in range(0, 768, 16))
    def row(y, pat, c): return ''.join(f'<rect x="{x * 16 + 1}" y="{y + r * 13}" width="14" height="12" rx="4" fill="{c}"/>' for r, line in enumerate(pat) for x in range(48) if line[x % len(line)] == '#')
    tree = ['.....#......', '....###.....', '...#####....', '....###.....', '...#####....', '..#######...', '...#####....', '..#######...', '.#########..', '.....#......', '.....#......']
    flake = ['...#....', '.#.#.#..', '..###...', '#######.', '..###...', '.#.#.#..', '...#....']
    zig = ['#...', '##.#', '.##.']
    return base('#1e4d3a') + row(260, zig, '#f2ead8') + row(320, flake, '#f2ead8') + row(436, zig, '#d8493a') + row(505, tree, '#f2ead8') + row(676, zig, '#d8493a') + row(740, flake, '#f2ead8') + row(856, zig, '#f2ead8') + \
        f'<g fill="none" stroke="#000" stroke-opacity=".22" stroke-width="3">{knit}</g>' + shade(.25, .45) + '''<path d="M186 0C200 130 290 196 384 196C478 196 568 130 582 0H500C490 72 444 112 384 112C324 112 278 72 268 0Z" fill="#d8493a" filter="url(#drop)"/><path d="M268 0C278 72 324 112 384 112C444 112 490 72 500 0Z" fill="#0f2a20"/>''' + \
        ''.join(f'<path d="M{384 + 104 * sin(a)} {8 + 108 * (1 - abs(sin(a)) ** 2.6) ** .6}L{384 + 184 * sin(a)} {10 + 184 * (1 - abs(sin(a)) ** 2.6) ** .6}" stroke="#0003" stroke-width="5"/>' for a in [x * .13 for x in range(-11, 12)]) + '<rect y="950" width="768" height="74" fill="#d8493a"/>' + ''.join(f'<path d="M{x} 952V1024" stroke="#0003" stroke-width="6"/>' for x in range(9, 768, 18)) + '<rect width="768" height="1024" fill="url(#side)" opacity=".5"/>'


ALL = [('Hoodie', hoodie), ('Suit', suit), ('Kurta', kurta), ('Striped shirt', stripes), ('Jersey', jersey), ('Doctor', doctor), ('Denim jacket', denim), ('Space suit', space), ('Chef', chef), ('Winter sweater', sweater)]
def svg(body): return f'<svg xmlns="http://www.w3.org/2000/svg" width="768" height="1024" viewBox="0 0 768 1024">{DEFS}{body}</svg>'
