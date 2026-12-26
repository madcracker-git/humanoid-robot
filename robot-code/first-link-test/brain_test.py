import sys, time, random
from link import Link, pack, unpack
assert unpack(pack("M 60 -40")) == "M 60 -40" and unpack(b"M 61 -40*00\n") is None and unpack(b"junk") is None
l = Link(sys.argv[1]); ms, lost, wrong = [], 0, 0
for i in range(int(sys.argv[2])):
    a, b = random.randint(-100, 100), random.randint(-100, 100); t = time.perf_counter()
    l.send("M %d %d" % (a, b)); r = l.read(1)
    if r is None: lost += 1; print("lost no.", i)
    elif r.split()[3:] != [str(a), str(b)]: wrong += 1
    else: ms.append((time.perf_counter() - t) * 1000)
ms.sort(); print("brain: %d answered, %d lost, %d wrong; there and back: typical %.1f ms, slowest %.1f ms" % (len(ms), lost, wrong, ms[len(ms)//2], ms[-1]))
