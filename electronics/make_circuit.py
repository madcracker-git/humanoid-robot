"""Draws the robot's wiring diagram: circuit.svg and circuit.png (A3 landscape).

  python make_circuit.py                       draw both files
  python make_circuit.py --check build_it.txt  also compare the channels with the build steps

To move a servo to another channel, edit CHANNELS and run this again.
The PNG needs Playwright and an installed Chrome or Edge. The SVG needs nothing.
"""
import json, re, sys
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent

# channel: (joint, size of its resettable fuse in amps)
# Follows the build steps for the leg, shoulder and arm servos. Edit freely: the drawing adapts.
CHANNELS = {
    0: ("Right turn", 1.1),     1: ("Left turn", 1.1),
    2: ("Right hip", 1.1),      3: ("Left hip", 1.1),
    4: ("Right knee", 1.1),     5: ("Left knee", 1.1),
    6: ("Right ankle", 1.1),    7: ("Left ankle", 1.1),
    8: ("Right shoulder", 1.1), 9: ("Left shoulder", 1.1),
    10: ("Right elbow", 1.1),   11: ("Left elbow", 1.1),
    12: ("Right fingers", 0.75),  13: ("Left fingers", 0.75),
    14: ("Right thumb", 0.75),    15: ("Left thumb", 0.75),
}
RUN_A, STALL_A = (0.5, 0.9), 2.5       # one MG996R at 6 V, from its datasheet
PEAK_A = 50                            # the servo converter's rated short peak
SIDE_W, BATT_V, EFF = 17, 11.1, 0.9    # 5 V side in watts, battery volts, converter efficiency (a guess)

W, H = 1680, 1188                      # 4 units = 1 mm on A3
BAT, V6, V5, V3, GND, SIG = "#c62828", "#e67e00", "#8e24aa", "#00897b", "#1c1c1c", "#1e66d0"
INK, SOFT, WARN = "#1c1c1c", "#555555", "#b3261e"
out = []


def text(x, y, s, size=13, color=INK, bold=False, anchor="start", halo=False):
    h = ' stroke="#fff" stroke-width="4" paint-order="stroke" stroke-linejoin="round"' if halo else ""
    b = ' font-weight="700"' if bold else ""
    out.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" text-anchor="{anchor}"'
               f'{b}{h}>{escape(s)}</text>')


def box(x0, y0, x1, y1, fill="#fff", stroke=INK, width=2, dash=False, r=8):
    d = ' stroke-dasharray="9 6"' if dash else ""
    out.append(f'<rect x="{x0}" y="{y0}" width="{x1-x0}" height="{y1-y0}" rx="{r}" fill="{fill}" '
               f'stroke="{stroke}" stroke-width="{width}"{d}/>')


def wire(pts, color, width=3, dash=False):
    d = ' stroke-dasharray="9 5"' if dash else ""
    p = " ".join(f"{x},{y}" for x, y in pts)
    out.append(f'<polyline points="{p}" fill="none" stroke="{color}" stroke-width="{width}" '
               f'stroke-linejoin="round"{d}/>')


def pin(x, y, name, side, color, size=14):
    """A wire end: a dot on the part's edge and the pin's name just inside it."""
    out.append(f'<circle cx="{x}" cy="{y}" r="5" fill="{color}" stroke="#fff" stroke-width="1.5"/>')
    if side == "left":     text(x + 10, y + 5, name, size, bold=True)
    elif side == "right":  text(x - 10, y + 5, name, size, bold=True, anchor="end")
    elif side == "top":    text(x, y + 20, name, size, bold=True, anchor="middle")
    elif side == "bottom": text(x, y - 11, name, size, bold=True, anchor="middle")


def fuse(x0, x1, y, amps):
    box(x0, y - 27, x1, y + 27)
    mid = (x0 + x1) / 2
    text(mid, y - 5, "Fuse", 15, bold=True, anchor="middle"); text(mid, y + 14, amps, 15, anchor="middle")
    pin(x0, y, "", "left", BAT); pin(x1, y, "", "right", BAT)


def glass_fuse(x, y):
    out.append(f'<rect x="{x-17}" y="{y-5}" width="34" height="10" rx="2" fill="#fff" stroke="{INK}" stroke-width="1.8"/>')
    wire([(x - 17, y), (x + 17, y)], V6, 1.8)


def resettable(x, y, amps):
    out.append(f'<rect x="{x-16}" y="{y-7}" width="32" height="14" rx="7" fill="{"#ffd54a" if amps < 1 else "#ffb27a"}" stroke="{INK}" stroke-width="1.5"/>')
    text(x, y + 4, f"{amps:g}", 11, bold=True, anchor="middle")


def small_resistor(x, y, label, upright, side="right"):
    """A resistor of the guard board, with its value beside it."""
    w, h = (11, 22) if upright else (30, 11)
    out.append(f'<rect x="{x-w/2}" y="{y-h/2}" width="{w}" height="{h}" fill="#fff" stroke="{INK}" stroke-width="1.8"/>')
    if not upright: text(x, y - 9, label, 12, bold=True, anchor="middle")
    elif side == "right": text(x + 9, y + 4, label, 12, bold=True)
    else: text(x - 9, y + 4, label, 12, bold=True, anchor="end")


def resistor(x, y, label, ly):
    out.append(f'<rect x="{x-24}" y="{y-7}" width="48" height="14" fill="#fff" stroke="{V5}" stroke-width="2.5"/>')
    text(x, ly, label, 12, bold=True, anchor="middle")


def draw():
    out.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="420mm" height="297mm" viewBox="0 0 {W} {H}" '
               f'font-family="Arial, Helvetica, sans-serif">')
    out.append(f'<rect width="{W}" height="{H}" fill="#fff"/>')
    text(30, 42, "iPad mini robot: wiring", 30, bold=True)
    text(30, 68, "Keep the battery unplugged until every wire is checked. Pins are grouped by job here, "
                 "so go by the names printed on your boards.", 15, SOFT)

    # ---- battery, main fuse, cut-off, switch, lever connectors ----
    P, N = 190, 240                    # height of the + and - wires
    for x0, x1 in ((150, 170), (245, 265), (365, 385), (505, 525)):
        wire([(x0, P), (x1, P)], BAT, 6)
    wire([(150, N), (385, N)], GND, 6); wire([(505, N), (525, N)], GND, 6)
    box(30, 145, 150, 290, "#fdeeee")
    text(40, 170, "3S LiPo", 17, bold=True); text(40, 189, "battery", 17, bold=True)
    for i, t in enumerate(("11.1 V", "12.6 V full", "1500 mAh", "30C, XT60")):
        text(40, 214 + 18 * i, t, 13, SOFT)
    pin(150, P, "+", "right", BAT, 20); pin(150, N, "−", "right", GND, 20)
    fuse(170, 245, P, "15 A")
    text(207, 135, "At most 10 cm", 13, bold=True, anchor="middle"); text(207, 151, "from the plug", 13, bold=True, anchor="middle")
    box(265, 163, 365, 217); text(315, 186, "Main switch", 15, bold=True, anchor="middle")
    text(315, 205, "25 A, 12 V DC", 13, SOFT, anchor="middle")
    pin(265, P, "", "left", BAT); pin(365, P, "", "right", BAT)
    text(270, 262, "14 AWG red and black", 13, anchor="middle")
    box(385, 130, 505, 300, "#fdeeee")
    text(445, 151, "Low-battery", 15, bold=True, anchor="middle"); text(445, 169, "cut-off", 15, bold=True, anchor="middle")
    pin(385, P, "BAT+", "left", BAT, 11); pin(385, N, "BAT−", "left", GND, 11)
    pin(505, P, "OUT+", "right", BAT, 11); pin(505, N, "OUT−", "right", GND, 11)
    text(445, 220, "Off at 9.9 V", 14, bold=True, anchor="middle")
    text(445, 268, "On at 11.1 V", 13, SOFT, anchor="middle"); text(445, 286, "Mode: OUT", 13, SOFT, anchor="middle")

    p5, n5 = 525, 565
    wire([(615, P), (740, P)], BAT, 6); wire([(615, N), (740, N)], GND, 6)
    wire([(615, p5), (800, p5)], BAT, 4); wire([(615, n5), (800, n5)], GND, 4)
    box(525, 145, 615, 592, "#fdeeee")
    pin(525, P, "+", "left", BAT, 18); pin(525, N, "−", "left", GND, 18)
    for p, n in ((P, N), (p5, n5)):
        pin(615, p, "+", "right", BAT, 18); pin(615, n, "−", "right", GND, 18)
    text(570, 320, "Lever", 15, bold=True, anchor="middle"); text(570, 338, "connectors", 15, bold=True, anchor="middle")
    for i, t in enumerate(("5-way", "", "One joins", "every +", "", "One joins", "every −")):
        text(570, 360 + 17 * i, t, 13, anchor="middle")
    fuse(628, 698, p5, "3 A")
    box(712, p5 - 27, 788, p5 + 27)
    text(750, p5 - 11, "Thermal", 13, bold=True, anchor="middle"); text(750, p5 + 4, "cut-off", 13, bold=True, anchor="middle")
    text(750, p5 + 20, "110 °C, 10 A", 11, anchor="middle")
    pin(712, p5, "", "left", BAT); pin(788, p5, "", "right", BAT)
    text(677, 262, "14 AWG", 13, anchor="middle"); text(707, 584, "20 AWG", 13, anchor="middle")

    # ---- the two converters ----
    def converter(x0, x1, y0, y1, p, n, name, l1, l2, fill):
        mid = (x0 + x1) / 2
        box(x0, y0, x1, y1, fill)
        text(mid, y0 + 24, name, 16, bold=True, anchor="middle")
        text(mid, (p + n) / 2 - 2, l1, 14, SOFT, anchor="middle"); text(mid, (p + n) / 2 + 16, l2, 13, SOFT, anchor="middle")
        pin(x0, p, "IN+", "left", BAT, 13); pin(x0, n, "IN−", "left", GND, 13)

    wire([(930, P), (1062, P)], V6, 6); wire([(930, N), (1010, N)], GND, 6)
    converter(740, 930, 145, 265, P, N, "Servo converter", "Set to 6.0 V", "25 A", "#fff4e5")
    pin(930, P, "OUT+", "right", V6, 13); pin(930, N, "OUT−", "right", GND, 13)
    text(835, 284, "Leave its backup-battery leads", 12, anchor="middle"); text(835, 299, "empty, and cover their ends", 12, anchor="middle")
    text(970, 178, "14 AWG", 13, anchor="middle")
    for x in (958, 988):
        wire([(x, P), (x, 209)], V6); wire([(x, 221), (x, N)], GND)
        out.append(f'<path d="M{x-11} 210h22" stroke="{V6}" stroke-width="4.5"/><path d="M{x-11} 220h22" stroke="{INK}" stroke-width="4.5"/>')
    for i, (t, bd) in enumerate((("2 × 1000 µF", True), ("on the board", False), ("long leg to 6 V", False))):
        text(969, 262 + 16 * i, t, 12, bold=bd, anchor="middle")
    converter(800, 990, 490, 592, p5, n5, "5 V converter", "Fixed 5.2 V", "5 A", "#f6ebf9")
    wire([(855, 592), (855, 620)], V5, 4); wire([(916, 592), (916, 620)], GND, 4)
    pin(855, 592, "OUT+", "bottom", V5, 12); pin(916, 592, "OUT−", "bottom", GND, 12)
    text(928, 611, "20 AWG", 13)
    # ---- over-voltage guard: every 5 V wire starts here ----
    wire([(760, 700), (760, 800), (470, 800)], V5, 4)
    wire([(800, 700), (800, 860), (470, 860)], GND, 4)
    wire([(858, 700), (858, 789)], GND, 4); wire([(908, 700), (908, 789)], V5, 4)
    box(740, 620, 930, 700, "#fff1c9")
    text(835, 654, "Over-voltage guard", 15, bold=True, anchor="middle")
    text(835, 671, "shorts the 5 V line at 5.8 V", 12, SOFT, anchor="middle")
    pin(855, 620, "+", "top", V5, 15); pin(916, 620, "−", "top", GND, 15)
    for x, nme, c in ((760, "+", V5), (800, "−", GND), (858, "−", GND), (908, "+", V5)):
        pin(x, 700, nme, "bottom", c, 15)
    text(728, 640, "Every 5 V wire", 13, bold=True, anchor="end"); text(728, 657, "starts from the", 13, bold=True, anchor="end"); text(728, 674, "guard, never from", 13, bold=True, anchor="end"); text(728, 691, "the converter", 13, bold=True, anchor="end")

    # ---- diode, drawn like the real part, and the 5 V joint ----
    out.append('<rect x="898" y="711" width="20" height="36" rx="2" fill="#2b2b2b"/><rect x="900" y="734" width="16" height="7" fill="#e4e4e4"/>')
    text(926, 718, "Schottky diode, 5 A or 3 A", 13, bold=True); text(926, 734, "Stripe end toward", 13); text(926, 750, "the ESP32-S3", 13)
    wire([(908, 765), (1130, 765)], V5)
    box(895, 756, 921, 774, "#fff", V5, 2.5, r=3)
    text(926, 783, "3-way lever connector", 13, bold=True)

    # ---- servo fuse board, servos and driver ----
    first = 128
    pitch = min(36, 540 / max(1, len(CHANNELS) - 1))
    ys = {c: first + pitch * i for i, c in enumerate(sorted(CHANNELS))}
    top, bot = first - 19, max(max(ys.values()), N) + 19
    box(1010, top, 1215, bot, "#eaf5ec")
    text(1010, 100, "Servo fuse board", 16, bold=True)
    wire([(1010, P), (1062, P)], V6, 6)
    wire([(1062, min(ys.values()) - 8), (1062, max(ys.values()) - 8)], V6, 6)
    pin(1010, P, "", "left", V6); pin(1010, N, "", "left", GND)
    text(1019, P - 8, "Rail", 14, bold=True); text(1020, N + 5, "−", 18, bold=True)
    wire([(1180, top), (1180, 92), (1500, 92)], GND, 3)
    text(1350, 86, "One thin ground wire for the servo signals", 13, bold=True, anchor="middle")
    box(1500, 72, 1650, 1005, "#e6f4f1")
    pin(1180, top, "", "top", GND); pin(1500, 92, "GND", "left", GND, 13)
    for c, y in ys.items():
        joint, ptc = CHANNELS[c]
        wire([(1062, y - 8), (1215, y - 8)], V6, 2.5)
        resettable(1090, y - 8, ptc)
        glass_fuse(1133, y - 8)
        wire([(1215, y - 8), (1250, y - 8)], V6, 3); wire([(1215, y + 8), (1250, y + 8)], GND, 3)
        wire([(1450, y), (1500, y)], SIG, 3)
        box(1250, y - 16.5, 1450, y + 16.5, "#fff", INK, 1.5, r=5)
        for x, yy, col in ((1215, y - 8, V6), (1215, y + 8, GND), (1250, y - 8, V6), (1250, y + 8, GND), (1450, y, SIG), (1500, y, SIG)):
            out.append(f'<circle cx="{x}" cy="{yy}" r="4" fill="{col}"/>')
        text(1206, y + 13, "−", 14, bold=True, anchor="end"); box(1194, y - 14, 1207, y - 2, "#eaf5ec", "#eaf5ec", 0, r=0); text(1206, y - 3, "+", 14, bold=True, anchor="end")
        text(1183, y + 12, str(c), 14, bold=True, anchor="end")
        text(1258, y - 4, "red", 11); text(1258, y + 12, "brown", 11)
        text(1442, y + 4, "orange", 11, anchor="end")
        text(1294, y + 6, joint, 15, bold=True)
        text(1510, y + 4, "PWM", 12); text(1544, y + 6, str(c), 17, bold=True)
    text(1578, 400, "PCA9685", 15, bold=True); text(1578, 418, "servo", 13, SOFT); text(1578, 434, "driver", 13, SOFT)
    text(1578, 458, "I2C", 13, SOFT); text(1578, 474, "address", 13, SOFT); text(1578, 490, "0x40", 13, SOFT)
    text(1510, 730, "Leave V+ and the", 13, WARN, True); text(1510, 747, "screw terminal", 13, WARN, True); text(1510, 764, "empty", 13, WARN, True)
    box(632, 316, 995, 482, "#fff", "#bbb", 1.5)
    text(646, 337, "Connecting each servo", 15, bold=True)
    for k, t in enumerate(("Lift out the orange pin. Cover it with heat-shrink.", "Orange goes to the driver's PWM pin.",
                           "Red goes to + on the fuse board, brown to −.", "The plug also fits backward, and that can",
                           "burn the servo. Check each one.")):
        text(646, 356 + 17 * k, t, 14, WARN if k > 2 else INK, k > 2)
    wire([(646, 433), (981, 433)], "#ddd", 1)
    resettable(664, 448, 1.1); text(692, 453, "Resettable fuse, with its size in amps", 14)
    glass_fuse(664, 468); text(692, 473, "3 A fast glass fuse", 14)

    # ---- USB-C socket, resistors, iPad ----
    wire([(190, 870), (330, 870)], "#777", 9)
    box(30, 790, 190, 950, "#eef1f5"); box(44, 804, 164, 936, "#fff", "#9aa3af", 1.5, r=4)
    text(104, 866, "iPad mini", 19, bold=True, anchor="middle"); text(104, 887, "Lightning port", 13, SOFT, anchor="middle")
    text(260, 826, "USB-C to", 13, bold=True, anchor="middle"); text(260, 842, "Lightning cable", 13, bold=True, anchor="middle")
    text(260, 857, "that carries data", 13, anchor="middle")
    text(260, 900, "Never plug a", 13, WARN, True, "middle"); text(260, 916, "charger or a PC", 13, WARN, True, "middle"); text(260, 932, "into this socket", 13, WARN, True, "middle")
    wire([(470, 770), (610, 770), (610, 800)], V5); wire([(470, 830), (610, 830), (610, 800)], V5)
    out.append(f'<circle cx="610" cy="800" r="5" fill="{V5}"/>')
    resistor(545, 770, "22 kΩ", 758); resistor(545, 830, "22 kΩ", 851)
    wire([(470, 894), (822, 894)], SIG); wire([(470, 922), (822, 922)], SIG)
    box(330, 748, 470, 950, "#f6ebf9")
    text(342, 822, "USB-C", 15, bold=True); text(342, 840, "socket", 15, bold=True)
    text(342, 900, "Remove its", 12); text(342, 915, "own 5.1 kΩ", 12); text(342, 930, "resistors", 12)
    for y, nme, c in ((770, "CC1", V5), (800, "5V", V5), (830, "CC2", V5), (860, "GND", GND), (894, "D−", SIG), (922, "D+", SIG)):
        pin(470, y, nme, "right", c)
    pin(330, 870, "", "left", "#777")
    text(690, 793, "20 AWG red", 13, V5, True, "middle"); text(690, 853, "20 AWG black", 13, bold=True, anchor="middle")
    text(690, 888, "White", 13, SIG, True, "middle"); text(690, 916, "Green", 13, SIG, True, "middle")

    # ---- ESP32-S3 ----
    i2c = [(882, "GPIO10", "OE", SIG, "Servo off switch, blue"), (917, "3V3", "VCC", V3, "3.3 V, red"),
           (941, "GND", "GND", GND, "Ground, black"), (965, "GPIO8", "SDA", SIG, "I2C data, green"),
           (989, "GPIO9", "SCL", SIG, "I2C clock, yellow")]
    for y, a, b, c, lab in i2c:
        wire([(1070, y), (1500, y)], c); text(1285, y - 5, lab, 13, c, True, "middle"); pin(1500, y, b, "left", c, 13)
    wire([(1465, 882), (1465, 917)], V3, 2.5)
    out.append(f'<rect x="1459" y="889" width="12" height="21" fill="#fff" stroke="{V3}" stroke-width="2.5"/>')
    out.append(f'<circle cx="1465" cy="882" r="4" fill="{SIG}"/><circle cx="1465" cy="917" r="4" fill="{V3}"/>')
    text(1453, 904, "2.2 kΩ", 12, bold=True, anchor="end")
    cam = [(765, None, "5V", V5, "red"), (803, "GND", "GND", GND, "black"),
           (823, "GPIO17", "RX", SIG, "white"), (843, "GPIO18", "TX", SIG, "blue")]
    for y, a, b, c, lab in cam:
        if a: wire([(1070, y), (1130, y)], c)
        text(1100, y - 4, lab, 11, c, True, "middle")
    box(822, 789, 1070, 1005, "#e8f1fd")
    text(935, 960, "ESP32-S3", 19, bold=True, anchor="middle"); text(935, 979, "robot's brain", 13, SOFT, anchor="middle")
    pin(858, 789, "GND", "top", GND, 13); pin(908, 789, "5V", "top", V5, 13)
    pin(822, 894, "GPIO19", "left", SIG, 13); pin(822, 922, "GPIO20", "left", SIG, 13)
    for y, a, b, c, lab in i2c: pin(1070, y, a, "right", c, 13)
    for y, a, b, c, lab in cam:
        if a: pin(1070, y, a, "right", c, 13)

    # ---- camera board and distance sensor ----
    tof = [(765, "3V3", "VIN", V3, "red"), (803, "GND", "GND", GND, "black"),
           (823, "GPIO5", "SDA", SIG, "green"), (843, "GPIO6", "SCL", SIG, "yellow")]
    for y, a, b, c, lab in tof:
        wire([(1290, y), (1365, y)], c); text(1327, y - 4, lab, 11, c, True, "middle")
    box(1130, 697, 1290, 857, "#e8f1fd"); box(1365, 697, 1485, 857, "#e6f4f1")
    text(1210, 717, "Camera board", 15, bold=True, anchor="middle"); text(1210, 734, "ESP32-S3, right eye", 13, SOFT, anchor="middle")
    text(1425, 717, "VL53L5CX", 15, bold=True, anchor="middle"); text(1425, 732, "distance sensor,", 13, SOFT, anchor="middle")
    text(1425, 747, "left eye, 0x29", 13, SOFT, anchor="middle")
    for y, a, b, c, lab in cam: pin(1130, y, b, "left", c, 13)
    for y, a, b, c, lab in tof: pin(1290, y, a, "right", c, 13); pin(1365, y, b, "left", c, 13)

    # ---- the guard board, part by part ----
    box(822, 1015, 1650, 1174, "#fffaf0", "#b8860b", 2)
    text(836, 1034, "Inside the over-voltage guard", 14, bold=True); text(1056, 1034, "Its short is meant to blow the 3 A fuse.", 13)
    top, bot, base, gate = 1048, 1160, 1082, 1122
    wire([(862, top), (1405, top)], V5, 4); wire([(862, bot), (1405, bot)], GND, 4)
    text(856, top + 6, "+", 17, V5, True, "end"); text(856, bot + 6, "−", 17, bold=True, anchor="end")
    # divider: 2.2 k over two 3.3 k side by side
    wire([(900, top), (900, 1106)], INK, 2); wire([(900, 1106), (980, 1106)], INK, 2)
    wire([(885, 1106), (915, 1106)], INK, 2)
    for x in (885, 915): wire([(x, 1106), (x, bot)], INK, 2)
    small_resistor(900, 1077, "2.2 kΩ", True, "left")
    small_resistor(885, 1134, "3.3 kΩ", True, "left"); small_resistor(915, 1134, "3.3 kΩ", True)
    # TL431
    wire([(1010, 1094), (1010, base), (1115, base)], INK, 2); wire([(1010, 1122), (1010, bot)], INK, 2)
    box(980, 1092, 1040, 1124, "#fff", INK, 1.8, r=4); text(1010, 1113, "TL431", 13, bold=True, anchor="middle")
    text(976, 1102, "ref", 11, SOFT, anchor="end"); text(1005, 1088, "cathode", 11, SOFT, anchor="end"); text(1015, 1137, "anode", 11, SOFT)
    small_resistor(1052, base, "", False); text(1052, base - 9, "220 Ω", 12, bold=True, anchor="middle")
    # BC557
    wire([(1088, top), (1088, base)], INK, 2); small_resistor(1088, 1064, "470 Ω", True)
    wire([(1175, top), (1175, 1068)], INK, 2); wire([(1175, 1096), (1175, gate), (1330, gate)], INK, 2)
    wire([(1115, base), (1145, base)], INK, 2)
    box(1145, 1066, 1205, 1098, "#fff", INK, 1.8, r=4); text(1175, 1087, "BC557", 13, bold=True, anchor="middle")
    text(1142, 1095, "base", 11, SOFT, anchor="end"); text(1180, 1061, "emitter", 11, SOFT); text(1181, 1110, "collector", 11, SOFT)
    small_resistor(1204, gate, "", False); text(1204, gate + 19, "100 Ω", 12, bold=True, anchor="middle")
    # gate to minus: 1 k and 100 nF
    wire([(1240, gate), (1240, bot)], INK, 2); small_resistor(1240, 1141, "1 kΩ", True)
    wire([(1292, gate), (1292, 1138)], INK, 2); wire([(1292, 1144), (1292, bot)], INK, 2)
    out.append(f'<path d="M1282 1138h20M1282 1144h20" stroke="{INK}" stroke-width="2.5"/>'); text(1306, 1146, "100 nF", 12, bold=True)
    # BT151
    wire([(1365, top), (1365, 1092)], V5, 4); wire([(1365, 1126), (1365, bot)], GND, 4)
    box(1330, 1088, 1400, 1130, "#fff", INK, 1.8, r=4); text(1365, 1114, "BT151", 14, bold=True, anchor="middle")
    text(1327, 1117, "gate", 11, SOFT, anchor="end"); text(1372, 1083, "anode", 11, SOFT); text(1372, 1143, "cathode", 11, SOFT)
    for x, y in ((900, top), (900, 1106), (1088, base), (1088, top), (1175, top), (1240, gate), (1292, gate), (885, bot), (915, bot), (1010, bot), (1240, bot), (1292, bot)):
        out.append(f'<circle cx="{x}" cy="{y}" r="3" fill="{INK}"/>')
    for i, (t, b) in enumerate((("Thick lines: 20 AWG wire.", False), ("On the BT151's metal tab: heat", False), ("sink and thermal cut-off.", False),
                                ("Insulate that cut-off. The tab is", True), ("+5 V, the cut-off is battery +.", True),
                                ("Crimp the cut-off. Don't solder it.", False), ("2.2 kΩ and 3.3 kΩ: 1% parts.", False),
                                ("At 5.2 V, ref must read 2.18 to", False), ("2.28 V. It trips at 5.5 to 6.1 V.", False))):
        text(1428, 1034 + 16.5 * i, t, 13, WARN if b else INK, b)

    # ---- legend ----
    box(30, 312, 505, 398, "#fff", "#bbb", 1.5)
    text(44, 333, "Lines are coloured by voltage. Real wire colours are written.", 14, bold=True)
    for i, (c, lab) in enumerate([(BAT, "11.1 V battery"), (V6, "6 V servos"), (V5, "5 V"), (V3, "3.3 V"), (GND, "Ground, 0 V"), (SIG, "Signal")]):
        x, y = 44 + 162 * (i // 2), 355 + 25 * (i % 2)
        wire([(x, y), (x + 34, y)], c, 5); text(x + 42, y + 5, lab, 14)

    # ---- channel table ----
    box(30, 408, 505, 620, "#fff", "#bbb", 1.5)
    text(44, 429, "Servo channels, row on the fuse board, resettable fuse", 14, bold=True)
    half = max(8, -(-len(CHANNELS) // 2))
    for i, (ch, (joint, ptc)) in enumerate(sorted(CHANNELS.items())):
        step = 181 / half
        x, y = 44 + 232 * (i // half), 451 + step * (i % half)
        text(x + 20, y, str(ch), 15, bold=True, anchor="end"); text(x + 28, y, joint, 14)
        text(x + 172, y, "upper" if ch < 8 else "lower", 13, SOFT, anchor="end"); text(x + 214, y, f"{ptc:g} A", 13, anchor="end")
        wire([(x, y + 6), (x + 214, y + 6)], "#ddd", 1)

    # ---- current table, worked out from CHANNELS ----
    n = len(CHANNELS)
    run, stall = (n * RUN_A[0], n * RUN_A[1]), n * STALL_A
    batt = lambda amps: (min(amps, PEAK_A) * 6 + SIDE_W) / EFF / BATT_V
    box(30, 630, 505, 738, "#fff", "#bbb", 1.5)
    cols = [("Current", "Running", "All stalled"),
            (f"{n} servos", f"{run[0]:.0f} to {run[1]:.0f} A", f"{stall:.0f} A at first"),
            ("5 V side", "about 3 A", "about 3 A"),
            ("Battery", f"up to about {batt(run[1]):.0f} A", f"about {batt(stall):.0f} A at first")]
    for x, col in zip((44, 135, 250, 350), cols):
        for i, t in enumerate(col):
            text(x, 652 + 22 * i, t, 14, bold=(i == 0 or x == 44))
    text(44, 723, "Estimates. Servo converter: 25 A, with short peaks of 50 A.", 13, SOFT)

    # ---- notes ----
    box(30, 966, 805, 1170, "#fff7f6", WARN, 1.5)
    text(44, 988, "Before you plug anything in", 15, WARN, True)
    y = 1009
    for i, n in enumerate([
        "Measure both converters with nothing on their outputs: 6.0 V, and 4.9 to 5.25 V for the iPad.",
        "Test the 5 V converter under load for 15 minutes, then the guard. Both before any iPad is connected.",
        "Battery unplugged: the meter should beep between any two grounds, but not from + to ground.",
        "Hold the ESP32-S3's reset button down, power on: the servo driver's OE pin must read 2.4 V or more.",
        "Leave the ESP32-S3's port marked USB empty. Program it through the port marked UART or COM.",
        "Connect the iPad last, with the robot switched off, once every servo has been tested.",
        "Pull on every thick black wire: none may be loose. Replace a blown fuse with the same size only.",
        "Plug in the low-voltage alarm before every run, set to 3.5 V per cell. It warns before the cut-off trips.",
        "Walk only in short bursts, held or on a loose tether. A hip's fuse can switch off without warning.",
    ]):
        text(44, y, f"{i+1}.", 14, bold=True); text(64, y, n, 14); y += 18.8

    out.append("</svg>")
    return "\n".join(out)


def check(path):
    """Compare CHANNELS with the channel names and the resettable fuses in the build steps."""
    steps = json.loads(Path(path).read_text(encoding="utf8"))["steps"]
    found, size = {}, {}
    for s in steps:
        for amps, a, b in re.findall(r"([\d.]+) A for (?:channels )?(\d+) to (\d+)", s["note"]):
            size.update({c: float(amps) for c in range(int(a), int(b) + 1)})
        if any("driver" in str(w.get("to", "")) for w in s.get("wires", [])):
            for n, side, j in re.findall(r"\b(\d+) (right|left) (\w+)", s["note"]):
                found[int(n)] = f"{side} {j}".capitalize()
    found = {c: (j, size.get(c)) for c, j in found.items()}
    print("Channels match the build steps." if found == CHANNELS else f"DIFFERENT\n  steps: {found}\n  here:  {CHANNELS}")


def png(svg_path, png_path):
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        for ch in ("chrome", "msedge"):
            try:
                b = p.chromium.launch(channel=ch); break
            except Exception as e:
                err = e
        else:
            raise err
        page = b.new_page(viewport={"width": W, "height": H}, device_scale_factor=3)
        page.set_content("<style>body{margin:0}svg{display:block;width:%dpx;height:%dpx}</style>" % (W, H)
                         + svg_path.read_text(encoding="utf8"))
        page.screenshot(path=str(png_path))
        # Report any two labels that touch, or a label that leaves the page.
        bad = page.evaluate("""([W,H])=>{const t=[...document.querySelectorAll('text')].filter(e=>e.textContent)
          .map(e=>{const b=e.getBBox();return{s:e.textContent,x:b.x,y:b.y+b.height*.2,X:b.x+b.width,Y:b.y+b.height*.8}});const r=[];
          t.forEach((a,i)=>{if(a.x<8||a.X>W-8||a.y<4||a.Y>H-4)r.push('off page: '+a.s);
          t.slice(i+1).forEach(b=>{if(a.x<b.X&&b.x<a.X&&a.y<b.Y&&b.y<a.Y)r.push(a.s+' | '+b.s)})});
          const boxes=[...document.querySelectorAll('rect')].map(e=>e.getBBox());
          t.forEach(a=>boxes.forEach(b=>{const cy=(a.y+a.Y)/2;if(cy>b.y&&cy<b.y+b.height){for(const e of [b.x,b.x+b.width])
          if(a.x+1<e&&a.X-1>e)r.push('crosses a box edge: '+a.s)}}));return r}""", [W, H])
        print("\n".join(bad) or "No labels overlap or leave the page.")
        b.close()


if __name__ == "__main__":
    svg = HERE / "circuit.svg"
    svg.write_text(draw(), encoding="utf8")
    if "--check" in sys.argv:
        check(sys.argv[sys.argv.index("--check") + 1])
    png(svg, HERE / "circuit.png")
