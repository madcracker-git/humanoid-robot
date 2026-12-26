// Plays the robot's ESP32 on a Linux PC, with the real motion and safety core:  board_sim PORT SECONDS [new]
// "new" starts without any setup, as on a fresh board. "mute" stops answering 12 seconds in, as a cable that works one way only.
#include "../esp32/humanoid/core.h"
#include <errno.h>
#include <fcntl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
using namespace robot;
static double now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv) {
  if (argc < 3) return 1;
  int f = open(argv[1], O_RDWR | O_NOCTTY | O_NONBLOCK); if (f < 0) { perror(argv[1]); return 1; }
  termios a; tcgetattr(f, &a); cfmakeraw(&a); a.c_cflag |= CLOCAL | CREAD; tcsetattr(f, TCSANOW, &a); tcflush(f, TCIOFLUSH);
  static Core c; memset(&c.store, 0, sizeof c.store); c.begin((uint32_t)time(nullptr)); bool mute = argc > 3 && !strcmp(argv[3], "mute"); if (argc < 4 || mute) for (auto &k : c.store.cal) k.ok = true;
  Reader r; double start = now(), last = start, next = start; int n = 0, lines = 0, state = -1, legs = -1; float longest = 0, gap = 0; double heard = start;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  while (now() - start < atof(argv[2])) {
    next += .02; double w = next - now(); if (w > 0) usleep((useconds_t)(w * 1e6)); n++;
    char b[1024]; ssize_t k; while ((k = read(f, b, sizeof b)) > 0) for (ssize_t i = 0; i < k; i++) if (const char *l = r.feed(b[i])) {
      double t = now(); if (lines++ && t - heard > gap) gap = t - heard; heard = t; if (strcmp(l, "P") && strcmp(l, "HELLO")) printf("%7.2f  got   %s\n", t - start, l); c.command(l, false); }
    double t = now(); c.tick((float)(t - last)); last = t; if (n % 10 == 0) c.status();
    if (c.state != state || c.legs != legs) { state = c.state; legs = c.legs; int on = 0; for (float p : c.pulse) on += p > 0; printf("%7.2f  state %d, legs %d, %d servos on, hips %d%%\n", t - start, state, legs, on, (int)(c.work * 100)); }
    int m = c.takeOut(b, sizeof b); for (char *p = b, *e = b + m; p < e;) { char *q = (char *)memchr(p, '\n', e - p); if (!q) break; if (*p == 'T') printf("%7.2f  says  %.*s\n", t - start, (int)(q - p - 5), p + 2); p = q + 1; }
    if (m && !(mute && now() - start > 12) && write(f, b, m) < 0 && errno != EAGAIN) { perror("cable"); return 1; }
    if (c.enable) longest += .02f;
  }
  printf("%d lines received, longest silence %.2f s, servos allowed for %.1f s\n", lines, gap, longest); return 0;
}
