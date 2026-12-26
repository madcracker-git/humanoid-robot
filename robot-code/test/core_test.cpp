// Tests of the motion and safety core on a PC:  g++ -std=c++17 -O2 core_test.cpp -o core_test && ./core_test
// With an argument it writes the walk's poses, to be checked against the 3D model.
#include "../esp32/humanoid/core.h"
#include <string>
#include <random>
using namespace robot;
static int bad = 0, good = 0;
#define CHECK(x) do { if (x) good++; else { bad++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

struct Rig {
  Core c; std::string log; bool pinging = true; float t = 0, sincePing = 0; float onFor[JOINTS] = {}, longest[JOINTS] = {}, last[JOINTS], fastest = 0; bool had[JOINTS] = {};
  int most = 0;
  Rig(bool cal = true) { memset(&c.store, 0, sizeof c.store); c.begin(1); if (cal) for (auto &k : c.store.cal) k.ok = true; }
  void send(const char *s, bool bench = false) {
    char b[40]; if (!strcmp(s, "START") || !strcmp(s, "EDIT")) { snprintf(b, sizeof b, "%s %d", s, c.token); s = b; }
    c.command(s, bench); take();
  }
  void take() { char b[2048]; int n = c.takeOut(b, sizeof b); log.append(b, n); }
  bool said(const char *s) const { return log.find(s) != std::string::npos; }
  void run(float secs) {
    for (int k = 0, n = (int)lroundf(secs * 50); k < n; k++) {
      sincePing += .02f; if (pinging && sincePing >= .2f) { c.command("P", false); sincePing = 0; }
      c.tick(.02f); take(); t += .02f; int count = 0;
      for (int i = 0; i < JOINTS; i++) {
        bool p = c.pulse[i] > 0; count += p;
        if (p) { if (c.pulse[i] < US_MIN || c.pulse[i] > US_MAX) { CHECK(!"pulse out of range"); } }
        if (p && had[i]) { float v = fabsf(c.angle[i] - last[i]) / .02f; if (v > fastest) fastest = v; }
        onFor[i] = p ? onFor[i] + .02f : 0; if (onFor[i] > longest[i]) longest[i] = onFor[i];
        had[i] = p; last[i] = c.angle[i];
      }
      if (count > most) most = count;
      if (!c.enable && count) CHECK(!"signal although switched off");
    }
  }
  int powered() const { int n = 0; for (float p : c.pulse) n += p > 0; return n; }
};

static void poses(const char *file) {
  FILE *f = fopen(file, "w"); Rig r; const char *names[8] = {"turn_r", "turn_l", "hip_r", "hip_l", "knee_r", "knee_l", "ankle_r", "ankle_l"};
  for (int kind = 0; kind < 3; kind++) {
    Rig q; q.c.store.walkLimit = q.c.store.standLimit = 150; q.send("START"); q.send(kind == 0 ? "WALK 4" : kind == 1 ? "TURN 4" : "TURN -4"); int k = 0;
    while (q.c.legs != LIMP) {
      q.run(.02f); int every = q.c.legs == WALK ? 6 : 25;
      if (++k % every || (kind && q.c.legs != WALK)) continue;
      fprintf(f, "%s %.2f ", kind == 0 ? "walk" : kind == 1 ? "left" : "right", q.t);
      for (int i = 0; i < 8; i++) { float s = (i == HIP_R || i == HIP_L || i == ANKLE_R || i == ANKLE_L) ? -1.f : 1.f; fprintf(f, "%s%s=%.2fdeg", i ? "," : "", names[i], s * q.c.angle[i]); }
      fprintf(f, "\n");
    }
  }
  fclose(f);
}

int main(int argc, char **argv) {
  if (argc > 1) { poses(argv[1]); return 0; }
  { Rig r; r.run(2); CHECK(r.powered() == 0 && !r.c.enable && r.c.state == OFF); r.send("STAND"); r.send("WALK 4"); r.run(3); CHECK(!r.c.enable && r.powered() == 0); }   // nothing before Start
  { Rig r(false); r.send("START"); r.send("STAND"); r.run(2); CHECK(r.powered() == 0 && r.said("Set up all leg joints")); r.send("ARM 8 30"); r.run(.1f); CHECK(r.powered() == 0); }
  { Rig r; r.send("START"); r.send("STAND"); r.run(3); CHECK(r.c.legs == STAND && r.powered() == 8); r.pinging = false; r.run(.7f); CHECK(r.c.enable); r.run(.4f);     // watchdog
    CHECK(!r.c.enable && r.powered() == 0 && r.c.state == OFF && r.said("Nothing heard")); r.pinging = true; r.run(3); CHECK(!r.c.enable); }                             // no restart by itself
  { Rig r; r.send("START"); r.send("WALK 4"); r.run(20); CHECK(r.c.state == READY && r.c.legs == LIMP && r.powered() == 0); CHECK(r.fastest < 260); printf("fastest joint %.0f degrees/s, longest leg time %.1f s\n", r.fastest, r.longest[HIP_R]);
    CHECK(r.said("Sitting")); CHECK(!r.said("Fault")); }
  { Rig r; r.send("START"); r.send("WALK 4"); r.run(11); CHECK(r.c.legs == LIMP && r.c.rest > 3); r.send("STAND"); r.run(.1f); CHECK(r.c.legs == LIMP && r.said("resting")); r.run(30); r.send("STAND"); r.run(3); CHECK(r.c.legs == STAND); }  // rest is enforced
  for (int step = 0; step < 40; step++) { Rig r; r.send("START"); r.send("WALK 6"); r.run(2.9f + step * .13f); r.send("SIT"); r.run(8); CHECK(r.c.legs == LIMP && !r.said("Fault") && r.fastest < 260); }   // Sit at any moment
  { Rig r; r.send("START"); r.send("STAND"); r.run(60); CHECK(r.c.legs == LIMP && r.said("need rest") && !r.said("time limit") && r.longest[HIP_R] <= STAND_UNMEASURED); }   // sits down by itself in time
  { Rig r; r.send("START"); r.send("STAND"); r.run(4); r.send("OFF"); r.run(.02f); CHECK(r.powered() == 0 && !r.c.enable); }
  { Rig r; r.send("START"); r.send("TURN -4"); r.run(20); CHECK(r.c.legs == LIMP && !r.said("Fault")); r.send("WALK 7"); r.send("WALK 0"); r.send("WALK -3"); r.run(1); CHECK(r.powered() == 0); }
  // the cable works one way only: the iPad hears nothing, says HELLO, and the robot must stop
  { Rig r; r.send("START"); r.send("STAND"); r.run(3); r.pinging = false; for (int k = 0; k < 7; k++) { r.send("HELLO"); r.run(.2f); } CHECK(!r.c.enable && r.powered() == 0); }
  // a Start pressed while the cable was already out
  { Rig r; char old[40]; r.run(1); snprintf(old, sizeof old, "START %d", r.c.token); r.pinging = false; r.run(5); r.send(old); r.run(.3f); CHECK(!r.c.enable && r.c.state == OFF); }
  // a horn that is fitted too far off
  { Rig r; r.c.store.cal[KNEE_R].trim = 12; r.send("START"); r.send("WALK 2"); r.run(1); CHECK(r.powered() == 0 && r.said("Refit its horn")); r.c.store.cal[KNEE_R].trim = -12; r.c.store.cal[KNEE_L].scale = 1.3f; r.send("STAND"); r.run(1); CHECK(r.powered() == 0); r.c.store.cal[KNEE_L].scale = 1.05f; r.c.store.cal[KNEE_L].trim = 3; r.send("STAND"); r.run(1); CHECK(r.powered() == 8); r.send("OFF"); r.c.store.cal[KNEE_R].trim = 12; r.send("HIPS", true); r.run(1); CHECK(r.powered() == 0); }
  // arms: never more than 2 s, then a rest
  { Rig r; r.send("START"); for (int k = 0; k < 400; k++) { r.send(k & 1 ? "ARM 8 80" : "ARM 8 -40"); r.send(k & 1 ? "ARM 10 105" : "ARM 10 25"); r.run(.1f); } CHECK(r.longest[SHOULDER_R] <= 2.02f && r.longest[ELBOW_R] <= 2.02f && r.longest[ELBOW_R] > .5f); CHECK(!r.said("Fault")); }
  { Rig r; r.send("START"); r.send("ARM 9 999"); r.run(1.5f); CHECK(r.c.angle[SHOULDER_L] <= 80 && r.c.angle[SHOULDER_L] > 79); r.run(3); CHECK(r.powered() == 0); r.send("ARM 9 -40"); r.run(1.6f); CHECK(r.c.angle[SHOULDER_L] < -39); }
  // hands
  { Rig r; r.send("START"); r.send("GRIP 0"); r.run(3); CHECK(r.c.pulse[FINGERS_R] > 0 && r.c.angle[FINGERS_R] > 104); r.send("ARM 10 30"); r.run(.1f); CHECK(r.c.angle[ELBOW_R] >= 55 && r.said("Open the hand first")); r.run(10); CHECK(r.powered() == 0 && r.said("let go") && r.longest[FINGERS_R] <= 5.02f && r.longest[ELBOW_R] <= 2.02f); }
  { Rig r; r.send("START"); r.send("ARM 11 30"); r.run(4); r.send("GRIP 1"); r.run(1); CHECK(r.c.pulse[FINGERS_L] == 0 && r.said("Bend the elbow")); r.send("ARM 11 90"); r.run(4); r.send("ARM 9 -20"); r.run(4); r.send("HOLD 1"); r.run(1); CHECK(r.c.pulse[FINGERS_L] == 0); r.send("ARM 9 20"); r.run(4); r.send("HOLD 1"); r.run(2); CHECK(r.c.pulse[THUMB_L] > 0); r.send("OPEN 1"); r.run(.1f); CHECK(r.c.pulse[THUMB_L] == 0); r.send("HOLD 1"); r.run(.7f); CHECK(r.c.pulse[THUMB_L] == 0); }
  { Rig r; r.send("START"); r.send("GRIP 0"); r.run(1); r.send("WALK 2"); r.run(1); CHECK(r.c.legs == LIMP); }
  // setup
  { Rig r(false); r.send("SETUP 4 20"); r.run(.1f); CHECK(r.powered() == 0); r.send("EDIT"); r.send("SETUP 4 20"); r.run(.1f); CHECK(r.powered() == 1); r.send("SETUP 5 20"); r.run(.1f); CHECK(r.powered() == 1 && r.c.pulse[KNEE_L] == 0); r.run(4); CHECK(r.powered() == 0 && r.longest[KNEE_R] <= 2.02f);
    float a = r.c.toPulse(KNEE_R, 0); r.send("TRIM 4 5"); float b = r.c.toPulse(KNEE_R, 0); r.send("FLIP 4"); float c = r.c.toPulse(KNEE_R, 0); CHECK(fabsf(a - b) > 50 && fabsf(b - c) < .1f); r.send("OK 4 1"); CHECK(!r.c.store.cal[KNEE_R].ok && r.said("First move it")); r.send("SETUP 4 0"); r.run(3.1f); r.send("OK 4 1"); CHECK(!r.c.store.cal[KNEE_R].ok); r.send("SETUP 4 30"); r.run(3.1f); r.send("OK 4 1"); CHECK(r.c.store.cal[KNEE_R].ok); r.send("FLIP 4"); CHECK(!r.c.store.cal[KNEE_R].ok); r.send("TRIM 4 500"); CHECK(fabsf(r.c.store.cal[KNEE_R].trim) <= 20); r.send("START"); r.run(.1f); CHECK(r.c.state == SETUP); }
  // bench tests from the PC port
  { Rig r; r.pinging = false; r.send("JAM 4", true); r.run(5); CHECK(r.longest[KNEE_R] <= 2.02f && r.longest[KNEE_R] > 1.9f && r.said("Test ended after 2.0 s")); r.send("FUSE 2 7", true); r.run(.1f); CHECK(r.powered() == 0); r.send("FUSE 4", true); r.run(.1f); CHECK(r.powered() == 0); r.send("FUSE 4 7", true); r.run(130); CHECK(r.longest[KNEE_R] <= 120.1f && r.longest[KNEE_R] > 119 && r.powered() == 0); }
  { Rig r; r.pinging = false; r.send("HIPS", true); r.run(47); CHECK(r.c.legs == WALK); r.send("x", true); r.run(.02f); CHECK(r.powered() == 0 && r.said("stopped by you")); r.send("HIPS", true); r.run(320); CHECK(r.powered() == 0 && r.said("5 minutes")); CHECK(!r.said("Fault")); r.send("WALK 2", true); r.send("START", true); r.run(1); CHECK(r.powered() == 0); }
  { Rig r; r.send("LIMITS 60 90", true); CHECK(r.c.walkMax() == 30 && r.c.standMax() == 45); r.send("LIMITS 9999 9999"); CHECK(r.c.walkMax() <= 150); r.send("LIMITS 900 900"); CHECK(r.c.walkMax() == 150); r.send("LIMITS nan inf"); CHECK(r.c.walkMax() == 150); }
  // damaged memory and damaged lines
  { Core c; memset(&c.store, 0xA5, sizeof c.store); c.begin(1); CHECK(!c.legsReady() && c.store.cal[0].scale == 1); }
  { Reader r; const char *got = nullptr; int n = 0; for (const char *p = "P*50\nOFF*00\nP*5\nWALK 4\n*\n\nP*50\n"; *p; p++) if ((got = r.feed(*p))) { n++; CHECK(!strcmp(got, "P")); } CHECK(n == 2); for (int i = 0; i < 500; i++) CHECK(!r.feed('x')); CHECK(!r.feed('\n')); }
  // the guard itself
  { Rig r; r.send("START"); r.send("STAND"); r.run(4); r.c.store.cal[0].dir = 1; r.c.angle[SHOULDER_R] = 0; r.c.tick(.4f); CHECK(r.c.state == FAULT && !r.c.enable); r.send("START"); r.run(.1f); CHECK(r.powered() == 0); r.send("OFF"); r.send("START"); CHECK(r.c.state == READY); }
  // a Start that waited in the cable is too old after any stop
  { Rig r; char old[40]; snprintf(old, sizeof old, "START %d", r.c.token); r.send("START"); r.send("STAND"); r.run(3); r.pinging = false; r.run(2); CHECK(!r.c.enable); r.send(old); r.send("STAND"); r.run(1); CHECK(!r.c.enable && r.said("old command")); r.c.command("START", false); r.c.command("START 0", false); r.run(.5f); CHECK(!r.c.enable); }
  // 300,000 random commands: nothing may leave the limits
  std::mt19937 g(7); auto R = [&](int a, int b) { return (int)(g() % (unsigned)(b - a + 1)) + a; };
  static const char *W[] = {"START", "OFF", "STAND", "SIT", "WALK", "TURN", "ARM", "GRIP", "HOLD", "OPEN", "EDIT", "TRIM", "SCALE", "FLIP", "OK", "CAL", "HELLO", "LIMITS", "JAM", "FUSE", "HIPS", "junk", "START", "STAND", "WALK", "ARM", "SETUP"};
  Rig r; int faults = 0; float legMax = 0;
  for (int k = 0; k < 300000; k++) {
    char b[64]; const char *w = W[R(0, 26)]; int kind = R(0, 3);
    if (kind == 0) snprintf(b, sizeof b, "%s", w); else if (kind == 1) snprintf(b, sizeof b, "%s %d", w, R(-7, 17)); else snprintf(b, sizeof b, "%s %d %d", w, R(0, 15), R(-130, 130));
    if ((!strcmp(w, "START") || !strcmp(w, "EDIT")) && R(0, 3)) snprintf(b, sizeof b, "%s %d", w, r.c.token);
    if (!strcmp(w, "OFF") && R(0, 3)) continue;
    bool bench = R(0, 40) == 0; if (!strcmp(w, "LIMITS") && !bench) continue;
    r.c.command(b, bench); r.take(); if (!R(0, 30)) for (auto &q : r.c.store.cal) q.ok = true; r.pinging = R(0, 200) != 0; r.run(R(1, 12) * .02f);
    if (r.log.size() > 4000) { if (r.said("Fault")) { faults++; printf("%s\n", r.log.substr(r.log.find("Fault") - 200 > r.log.size() ? 0 : r.log.find("Fault") - 200, 300).c_str()); if (faults > 3) break; } r.log.clear(); }
    if (r.c.state != BENCH && r.onFor[HIP_R] > legMax) legMax = r.onFor[HIP_R];
  }
  CHECK(faults == 0); for (int i = SHOULDER_R; i <= ELBOW_L; i++) CHECK(r.longest[i] <= 2.03f); for (int i = FINGERS_R; i < JOINTS; i++) CHECK(r.longest[i] <= 5.03f);
  printf("random commands: %.0f simulated minutes, %d fault stops, most servos at once %d\n", r.t / 60, faults, r.most);
  printf("%d checks passed, %d failed\n", good, bad); return bad != 0;
}
