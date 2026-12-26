#!/usr/bin/env python3
"""Pretends to be the motor board: answers every command, stops the motors when commands stop."""
import sys, time
from link import Link
l = Link(sys.argv[1]); end = time.monotonic() + float(sys.argv[2]); n = stops = 0; moving = False
while time.monotonic() < end:
    t = l.read(0.3)
    if t is None:
        if moving: stops += 1; moving = False       # safety stop: nothing heard for 0.3 s
        continue
    if t.startswith("M "):
        n += 1; moving = t != "M 0 0"; l.send("S %d %d %s" % (n % 400, 87, t[2:]))
print("board: %d commands, %d safety stop(s)" % (n, stops))
