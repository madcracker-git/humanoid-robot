"""Touches the iPad's screen for a test (brain started with ROBOT_TEST=1):
tap.py X,Y            taps          tap.py X,Y>X2,Y2      swipes          tap.py 1.5      waits so many seconds"""
import fcntl, struct, sys, time
f = open('/dev/input/event0', 'r+b', buffering=0)
def rng(code): b = bytearray(24); fcntl.ioctl(f, 0x80184540 + code, b); return struct.unpack('6i', b)[1:3]
(x0, x1), (y0, y1) = rng(0), rng(1)
def ev(*e): f.write(b''.join(struct.pack('llHHi', 0, 0, *v) for v in e))
def at(x, y): return (3, 0, x0 + int(x) * (x1 - x0 + 1) // 768), (3, 1, y0 + int(y) * (y1 - y0 + 1) // 1024)
for a in sys.argv[1:]:
    if ',' not in a: time.sleep(float(a)); continue
    p = [tuple(map(int, q.split(','))) for q in a.split('>')]
    ev(*at(*p[0]), (1, 330, 1), (0, 0, 0)); time.sleep(.1)
    for k in range(1, 7) if len(p) > 1 else (): ev(*at(p[0][0] + (p[1][0] - p[0][0]) * k / 6, p[0][1] + (p[1][1] - p[0][1]) * k / 6), (0, 0, 0)); time.sleep(.03)
    ev((1, 330, 0), (0, 0, 0)); time.sleep(.1)
