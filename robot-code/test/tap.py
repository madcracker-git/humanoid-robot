"""Taps the iPad's screen for a test (brain started with ROBOT_TEST=1):  tap.py X Y [X Y ...]   a lone number waits so many seconds"""
import fcntl, struct, sys, time
f = open('/dev/input/event0', 'r+b', buffering=0)
def rng(code): b = bytearray(24); fcntl.ioctl(f, 0x80184540 + code, b); return struct.unpack('6i', b)[1:3]
(x0, x1), (y0, y1) = rng(0), rng(1)
def ev(*e): f.write(b''.join(struct.pack('llHHi', 0, 0, *v) for v in e))
for a in sys.argv[1:]:
    if ',' not in a: time.sleep(float(a)); continue
    x, y = map(int, a.split(','))
    ev((3, 0, x0 + x * (x1 - x0 + 1) // 768), (3, 1, y0 + y * (y1 - y0 + 1) // 1024), (1, 330, 1), (0, 0, 0)); time.sleep(.12); ev((1, 330, 0), (0, 0, 0)); time.sleep(.1)
