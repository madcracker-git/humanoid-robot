#!/usr/bin/env python3
"""Wired link between the iPad (brain) and a motor board, over the iPad's USB cable.

The iPad is the USB device, the board is the USB host (ESP32-S3, or a PC for testing).
Lines of text, each with a checksum:   M 60 -40*5C   (motors left, right in percent)
                                       S 123 87*..   (distance in cm, battery in percent)
"""
import os, select, termios, time, tty


def pack(text):
    c = 0
    for b in text.encode():
        c ^= b
    return b"%s*%02X\n" % (text.encode(), c)


def unpack(line):
    """The text, or None if the line was damaged on the way."""
    try:
        text, c = line.strip().decode("ascii").rsplit("*", 1)
        return text if pack(text) == b"%s*%s\n" % (text.encode(), c.encode()) else None
    except ValueError:
        return None


class Link:
    def __init__(self, port):
        self.fd, self.buf = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK), b""
        tty.setraw(self.fd)
        a = termios.tcgetattr(self.fd)
        a[2] = (a[2] | termios.CLOCAL | termios.CREAD) & ~termios.HUPCL     # a wire, not a modem: never hang up
        termios.tcsetattr(self.fd, termios.TCSANOW, a)
        termios.tcflush(self.fd, termios.TCIOFLUSH)

    def send(self, text):
        os.write(self.fd, pack(text))

    def read(self, wait):
        """The next good line within `wait` seconds, else None."""
        end = time.monotonic() + wait
        while True:
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                t = unpack(line)
                if t is not None:
                    return t
            left = end - time.monotonic()
            if left <= 0 or not select.select([self.fd], [], [], left)[0]:
                return None
            data = os.read(self.fd, 4096)
            if not data:
                raise ConnectionError("the cable or the other side is gone")
            self.buf = (self.buf + data)[-8192:]
