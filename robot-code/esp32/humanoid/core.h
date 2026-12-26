// Humanoid robot: motion and safety core. Plain C++, no hardware in here.
// The ESP32 program, the simulated robot and the tests all use this same file.
// Angles are in degrees from the straight standing robot, as in step 73 of the manual:
//   turn + = toes to the robot's left, hip + = thigh forward, knee + = bent, ankle + = shin leans forward,
//   shoulder + = arm forward, elbow + = bent, fingers and thumb + = closing.
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>

namespace robot {

const float RPI = 3.14159265f;
enum { TURN_R, TURN_L, HIP_R, HIP_L, KNEE_R, KNEE_L, ANKLE_R, ANKLE_L, SHOULDER_R, SHOULDER_L, ELBOW_R, ELBOW_L,
       FINGERS_R, FINGERS_L, THUMB_R, THUMB_L, JOINTS };

struct Joint { const char *name; float lo, hi;      // limits in use
               float setLo, setHi;                  // limits in setup, one joint at a time, robot held
               float mid;                           // angle at which the servo stands in its middle
               int dir;                             // expected turning direction, to be checked in setup
               float trimMax; };
static const Joint JOINT[JOINTS] = {
  {"right turn", -5, 5, -5, 5, 0, -1, 20},      {"left turn", -5, 5, -5, 5, 0, -1, 20},
  {"right hip", 10, 50, 0, 45, 0, -1, 20},      {"left hip", 10, 50, 0, 45, 0, 1, 20},
  {"right knee", 18, 75, 0, 60, 0, -1, 20},     {"left knee", 18, 75, 0, 60, 0, 1, 20},
  {"right ankle", -5, 30, -5, 30, 0, -1, 20},   {"left ankle", -5, 30, -5, 30, 0, 1, 20},
  {"right shoulder", -40, 80, -30, 45, 0, -1, 20}, {"left shoulder", -40, 80, -30, 45, 0, 1, 20},
  {"right elbow", 25, 105, 60, 105, 90, -1, 20},  {"left elbow", 25, 105, 60, 105, 90, 1, 20},
  {"right fingers", 0, 105, 0, 45, 54, 1, 50},  {"left fingers", 0, 105, 0, 45, 54, -1, 50},
  {"right thumb", 0, 65, 0, 45, 54, 1, 50},     {"left thumb", 0, 65, 0, 45, 54, -1, 50},
};

// ---- numbers that you may tune, but only downward for more care ---------------------------------------
const float THIGH = 56, SHIN = 76;       // mm between the leg's joints
const float FOOT_X = -9;                 // foot under the balance point, mm
const float Z_STAND = 126, Z_LOW = 107;  // hip to ankle, mm
const float LIFT = 18, HALF_STEP = 8;    // mm
const float PERIOD = 1.8f;               // seconds for two steps
const float WATCHDOG = 1.0f;             // seconds of silence, then all servos off
const float MOVE_LIMIT = 2.0f;           // longest time that an arm servo is powered for one move
const float GRIP_LIMIT = 5.0f;           // longest grip
const float ARM_SPEED = 80;              // degrees a second, on average
const float WALK_UNMEASURED = 12, STAND_UNMEASURED = 15;  // seconds, until step 71 of the manual is done
const float MEASURED_MAX = 150;          // never trust more than half of the 5 minute test
const float US_PER_DEG = 2000.0f / 180;  // servo pulse, 500 to 2500 microseconds for 180 degrees
const float US_MIN = 600, US_MAX = 2400;
const int MAX_STEPS = 6;
// --------------------------------------------------------------------------------------------------------

struct Cal { int8_t dir; bool ok; float trim, scale; };
struct Store { uint32_t magic; Cal cal[JOINTS]; float walkLimit, standLimit; };   // limits 0 = not measured
const uint32_t MAGIC = 0x48523031;

inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float smooth(float u) { u = clampf(u, 0, 1); return u * u * (3 - 2 * u); }

inline void defaults(Store &s) {
  memset(&s, 0, sizeof s); s.magic = MAGIC;
  for (int i = 0; i < JOINTS; i++) { s.cal[i].dir = JOINT[i].dir; s.cal[i].scale = 1; }
}
// Values from memory are never trusted blindly.
inline bool valid(const Store &s) {
  if (s.magic != MAGIC) return false;
  for (int i = 0; i < JOINTS; i++) {
    const Cal &c = s.cal[i];
    if ((c.dir != 1 && c.dir != -1) || !(fabsf(c.trim) <= JOINT[i].trimMax) || !(c.scale >= .7f && c.scale <= 1.4f)) return false;
  }
  return s.walkLimit >= 0 && s.walkLimit <= MEASURED_MAX && s.standLimit >= 0 && s.standLimit <= MEASURED_MAX;
}

struct Foot { float x, z, turn; };       // x: back of the hip is +, z: below the hip, mm

inline bool legAngles(const Foot &f, float &hip, float &knee, float &ankle) {
  float d = hypotf(f.x, f.z), c = (d * d - THIGH * THIGH - SHIN * SHIN) / (2 * THIGH * SHIN);
  if (!(c > -1 && c < 1)) return false;
  float k = acosf(c), h = atan2f(f.x, f.z) - asinf(SHIN * sinf(k) / d);
  const float D = 180 / RPI;
  hip = -h * D; knee = k * D; ankle = knee - hip;       // the sole stays level
  return true;
}

// One foot at moment u (0..1) of its cycle: on the ground until 0.6, then through the air.
inline Foot stepFoot(float u, float stride, float lift, float turn, float side) {
  u -= floorf(u); float v = clampf((u - .6f) / .4f, 0, 1);
  float s = u < .6f ? -1 + 2 * u / .6f : 1 - 2 * smooth(v);
  // Turning on the spot also moves the feet a little, since they stand 60 mm beside the middle.
  return {FOOT_X + s * (stride + side * turn * 60 * RPI / 180), Z_STAND - lift * sinf(RPI * v), -s * turn};
}

enum State { OFF, READY, SETUP, BENCH, FAULT };
enum Legs { LIMP, POWERUP, RISE, STAND, WALK, LOWER };

class Core {
public:
  Store store; float pulse[JOINTS];      // microseconds, 0 = no signal, limp
  bool enable = false;                   // drives the servo driver's OE pin
  State state = OFF; Legs legs = LIMP;
  float work = 0, rest = 0;              // share of the hips' allowed time used, and seconds of rest still due
  float angle[JOINTS]; bool saveNeeded = false;
  char out[1024]; int outLen = 0;        // lines to send
  int token = 1;                         // changes at every stop: an old Start, still waiting in a cable, no longer fits
  uint32_t boot = 0; int benchKind = 0; float benchT = 0;

  void begin(uint32_t id) {
    if (!valid(store)) defaults(store);
    boot = id; token = id % 999 + 1;
    for (int i = 0; i < JOINTS; i++) { angle[i] = from[i] = to[i] = restAngle(i); on[i] = armRest[i] = 0; t0[i] = dur[i] = 0; powered[i] = false; }
    allOff(OFF);
  }

  void allOff(State s) {
    if (legs != LIMP) legsLimp();
    for (int i = 0; i < JOINTS; i++) { if (powered[i] && i >= SHOULDER_R) limpArm(i); powered[i] = false; pulse[i] = 0; }
    for (int s2 = 0; s2 < 2; s2++) grip[s2] = 0;
    enable = false; state = s; setupJoint = -1; steps = 0; raw = false; token = token % 999 + 1;
  }
  void fault(const char *why) { allOff(FAULT); say("T Fault: %s. Servos are off.", why); }

  float walkMax() const { return store.walkLimit > 0 ? store.walkLimit : WALK_UNMEASURED; }
  float standMax() const { return store.standLimit > 0 ? store.standLimit : STAND_UNMEASURED; }
  bool legsReady() const { for (int i = TURN_R; i <= ANKLE_L; i++) if (!store.cal[i].ok) return false; return true; }
  bool armReady(int i) const { return store.cal[i].ok; }

  // ---- commands --------------------------------------------------------------------------------------
  // bench: the line came from the PC port, not from the iPad
  void command(const char *line, bool bench) {
    char w[16] = ""; float a = 0, b = 0; int n = sscanf(line, "%15s %f %f", w, &a, &b);
    if (n < 1) return;
    if (!isfinite(a) || !isfinite(b) || fabsf(a) > 1000 || fabsf(b) > 1000) { say("T Number not understood."); return; }
    if (state == BENCH) {                                                  // any line ends a bench test, except the iPad's own ticking
      if (bench || (strcmp(w, "P") && strcmp(w, "HELLO") && strcmp(w, "CAL"))) stopBench("stopped by you");
      return;
    }
    // HELLO means that the iPad hears nothing from us. It doesn't count, so a cable that works one way only stops the robot.
    if (!bench && strcmp(w, "HELLO")) { if (silence > WATCHDOG) token = token % 999 + 1; silence = 0; }
    if (!strcmp(w, "P")) return;
    if (!strcmp(w, "HELLO")) { hello(); return; }
    if (!strcmp(w, "OFF")) { allOff(OFF); say("T Servos are off."); return; }
    if (!strcmp(w, "CAL")) { for (int i = 0; i < JOINTS; i++) sayCal(i); return; }
    if (!strcmp(w, "LIMITS")) { setLimits(a, b, n); return; }
    if (bench && benchCommand(w, a, b, n)) return;
    if (bench) { say("T Only the iPad can do that. Type HELP."); return; }
    if (!strcmp(w, "START") || !strcmp(w, "EDIT")) {
      if (n < 2 || (int)a != token) { say("T An old command was ignored."); return; }
      if (w[0] == 'S') start(); else edit(); return;
    }
    if (!strcmp(w, "SETUP")) { setup(n, a, b); return; }
    if (!strcmp(w, "TRIM") || !strcmp(w, "SCALE") || !strcmp(w, "FLIP") || !strcmp(w, "OK")) { calibrate(w, n, a, b); return; }
    if (state != READY) { say("T Press Start first."); return; }
    if (!strcmp(w, "STAND")) { if (rise()) steps = 0; }
    else if (!strcmp(w, "SIT")) sit();
    else if (!strcmp(w, "WALK")) walk(a, 1, 0);
    else if (!strcmp(w, "TURN")) walk(fabsf(a), 0, a < 0 ? -1 : 1);
    else if (!strcmp(w, "ARM")) arm((int)a, b, n);
    else if (!strcmp(w, "GRIP") || !strcmp(w, "HOLD")) closeHand(a > 0, w[0] == 'G');
    else if (!strcmp(w, "OPEN")) openHand(a > 0);
    else say("T Unknown command.");
  }

  // ---- called 50 times a second ------------------------------------------------------------------------
  void tick(float dt) {
    if (!(dt > 0)) return;
    if (dt > .25f && enable) { fault("the program was too slow"); return; }
    silence += dt;
    if ((state == READY || state == SETUP) && silence > WATCHDOG) { allOff(OFF); say("T Nothing heard from the iPad for a second. Servos are off."); }
    for (int i = SHOULDER_R; i < JOINTS; i++) armTick(i, dt);
    for (int s = 0; s < 2; s++) gripTick(s, dt);
    if (state == SETUP) setupTick(dt);
    if (state == BENCH) benchTick(dt);
    legTick(dt);
    if (enable && !guard()) { fault("a movement outside the limits"); return; }
    for (int i = 0; i < JOINTS; i++) pulse[i] = enable && powered[i] ? toPulse(i, angle[i]) : 0;
  }

  void status() {
    int mask = 0; for (int i = 0; i < JOINTS; i++) if (store.cal[i].ok) mask |= 1 << i;
    say("S %d %d %d %d %d %d %d %d %d", state, legs, (int)lroundf(work * 100), (int)ceilf(rest), grip[0] > 0, grip[1] > 0, mask,
        store.walkLimit > 0 && store.standLimit > 0, token);
  }
  void hello() { say("H 1 %lu", (unsigned long)boot); }
  int takeOut(char *to, int max) { int n = outLen < max ? outLen : max; memcpy(to, out, n); memmove(out, out + n, outLen - n); outLen -= n; return n; }

  float rawPulse(int i, float a) const { const Cal &c = store.cal[i]; return 1500 + c.dir * ((a - JOINT[i].mid) * c.scale + c.trim) * US_PER_DEG; }
  float toPulse(int i, float a) const { return clampf(rawPulse(i, a), US_MIN, US_MAX); }

private:
  bool powered[JOINTS]; float from[JOINTS], to[JOINTS], t0[JOINTS], dur[JOINTS], on[JOINTS], armRest[JOINTS];
  float silence = 0, legT = 0, legOn = 0, phase = 0; int steps = 0; float gaitStride = 0, gaitTurn = 0; bool sitAfter = false;
  float grip[2] = {0, 0}; bool gripFull[2] = {false, false}; int setupJoint = -1; float setupT = 0; bool raw = false; uint8_t seen[JOINTS] = {};
  Foot foot[2] = {{FOOT_X, Z_LOW, 0}, {FOOT_X, Z_LOW, 0}};

  static float restAngle(int i) { return i == ELBOW_R || i == ELBOW_L ? 60 : 0; }

  void say(const char *f, ...) {
    char t[160]; va_list v; va_start(v, f); int n = vsnprintf(t, sizeof t, f, v); va_end(v);
    if (n >= (int)sizeof t) n = sizeof t - 1;
    uint8_t c = 0; for (int i = 0; i < n; i++) c ^= (uint8_t)t[i];
    if (outLen + n + 4 < (int)sizeof out) outLen += snprintf(out + outLen, sizeof out - outLen, "%s*%02X\n", t, c);
  }
  void sayCal(int i) { const Cal &c = store.cal[i]; say("C %d %d %.1f %.2f %d", i, c.dir, c.trim, c.scale, c.ok); }

  void start() {
    if (state != OFF) { say(state == READY ? "T Already started." : "T Press Stop first."); return; }
    state = READY; enable = true; say("T Started. Hold the robot by the body.");
  }

  // ---- legs --------------------------------------------------------------------------------------------
  bool rise() {
    if (legs == STAND || legs == RISE || legs == POWERUP) return true;
    if (legs != LIMP) { say("T Wait until it sits."); return false; }
    if (!legsReady()) { say("T Set up all leg joints first."); return false; }
    if (rest > 0 || work > .5f) { say("T The hips are resting. Wait %d s.", (int)ceilf(restLeft())); return false; }
    if (!legsReach()) return false;
    beginRise(); return true;
  }
  // A servo can't turn further than its pulse limits, so a horn fitted some teeth wrong would tilt the soles.
  bool legsReach() {
    const float z[2] = {Z_LOW, Z_STAND};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 2; k++) {
      float a[3]; if (!legAngles({FOOT_X, z[k], 0}, a[0], a[1], a[2])) return false;
      for (int j = 0; j < 3; j++) { int i = HIP_R + 2 * j + s; float p = rawPulse(i, a[j]); if (p < US_MIN || p > US_MAX) { say("T The %s can't turn far enough. Refit its horn, the trim or size is too large.", JOINT[i].name); return false; } }
    }
    return true;
  }
  void beginRise() {
    legs = POWERUP; legT = 0; legOn = 0; sitAfter = false; phase = 0;
    foot[0] = foot[1] = {FOOT_X, Z_LOW, 0}; poseLegs();
  }
  float restLeft() const { float r = rest, w = (work - .5f) * recoverTime(); return r > w ? r : w; }
  float recoverTime() const { float m = walkMax() > standMax() ? walkMax() : standMax(); return 2 * m; }
  void sit() {
    if (legs == LIMP) { say("T It is already sitting."); return; }
    if (legs == WALK) {                                                    // finishes the steps that it is in
      int k = (int)ceilf(phase + .6f) * 2; if (k < steps) steps = k;
      sitAfter = true; return;
    }
    if (legs != LOWER) lower();
  }
  void lower() { from[HIP_R] = foot[0].z; legs = LOWER; legT = 0; }
  void legsLimp() { for (int i = TURN_R; i <= ANKLE_L; i++) powered[i] = false; if (legOn > rest) rest = legOn; legs = LIMP; steps = 0; legOn = 0; }
  void walk(float n, float stride, float turn) {
    int k = (int)n;
    if (k < 1 || k > MAX_STEPS) { say("T 1 to %d steps.", MAX_STEPS); return; }
    if (legs == WALK) { say("T It is still walking."); return; }
    if (grip[0] > 0 || grip[1] > 0) { say("T Open the hands first."); return; }
    for (int i = SHOULDER_R; i <= ELBOW_L; i++) if (powered[i]) { say("T Wait until the arms have stopped."); return; }
    float around = legs == LIMP ? 4.9f : 2.8f;                             // getting up and sitting down count too
    if (work + around / standMax() + walkTime(k) / walkMax() > .95f) { say("T Too much for the hips now. Let it rest."); return; }
    if (!rise()) return;
    steps = (k + 1) / 2 * 2; gaitStride = stride * HALF_STEP; gaitTurn = turn * 4.5f; sitAfter = true;
  }
  static float walkTime(int k) { return (k + 1) / 2 * PERIOD + .5f; }

  void legTick(float dt) {
    if (legs == LIMP) {
      rest = rest > dt ? rest - dt : 0; work -= dt / recoverTime(); if (work < 0) work = 0; return;
    }
    legT += dt; legOn += dt;
    bool measuring = state == BENCH;
    if (!measuring) {
      work += dt / (legs == WALK ? walkMax() : standMax());
      if (work >= 1) { legsLimp(); work = 1; say("T The hips reached their time limit and are off. Hold the robot!"); return; }
      if (work > 1 - clampf(2.4f / standMax(), .1f, .7f) && legs == STAND) { steps = 0; say("T The hips need rest. Sitting down."); lower(); }
    }
    if (legs == POWERUP) {                                                 // one servo after the other, for the battery's sake
      static const int order[8] = {HIP_R, HIP_L, KNEE_R, KNEE_L, ANKLE_R, ANKLE_L, TURN_R, TURN_L};
      int k = (int)(legT / .08f); for (int i = 0; i < 8 && i <= k; i++) powered[order[i]] = true;
      if (legT > 1) { legs = RISE; legT = 0; }
    } else if (legs == RISE) {
      float z = Z_LOW + (Z_STAND - Z_LOW) * smooth(legT / 1.4f); foot[0] = foot[1] = {FOOT_X, z, 0};
      if (legT >= 1.4f) { legs = STAND; legT = 0; }
    } else if (legs == STAND) {
      foot[0] = foot[1] = {FOOT_X, Z_STAND, 0};
      if (steps > 0 && legT > .5f) { legs = WALK; legT = 0; phase = 0; }
      else if (sitAfter && steps == 0 && legT > .3f) lower();
    } else if (legs == WALK) {
      phase += dt / PERIOD;
      float total = steps / 2.0f;
      if (measuring) total = 1e9f;
      if (phase >= total - 1e-4f) { legs = STAND; legT = 0; steps = 0; foot[0] = foot[1] = {FOOT_X, Z_STAND, 0}; }
      else {
        float left = total - phase, a = smooth(phase / .5f) * smooth(left / .5f);    // grows in and fades out
        foot[0] = stepFoot(phase + .05f, a * gaitStride, LIFT, a * gaitTurn, 1);
        foot[1] = stepFoot(phase + .55f, a * gaitStride, LIFT, a * gaitTurn, -1);
      }
    } else if (legs == LOWER) {
      float z = from[HIP_R] + (Z_LOW - from[HIP_R]) * smooth(legT / 1.4f); foot[0] = foot[1] = {FOOT_X, z, 0};
      if (legT >= 1.6f) { legsLimp(); say("T Sitting, legs are off. Let it rest."); return; }
    }
    poseLegs();
  }
  void poseLegs() {
    for (int s = 0; s < 2; s++) {
      angle[TURN_R + s] = foot[s].turn;
      if (!legAngles(foot[s], angle[HIP_R + s], angle[KNEE_R + s], angle[ANKLE_R + s])) angle[KNEE_R + s] = 999;   // the guard stops it
    }
  }

  // ---- arms and hands ----------------------------------------------------------------------------------
  void limpArm(int i) { powered[i] = false; armRest[i] = on[i] > 1 ? on[i] : 1; on[i] = 0; angle[i] = i >= FINGERS_R ? 0 : angle[i]; }
  bool move(int i, float target) {
    if (!store.cal[i].ok) { say("T Set up the %s first.", JOINT[i].name); return false; }
    target = clampf(target, JOINT[i].lo, JOINT[i].hi);
    float d = fabsf(target - angle[i]) / ARM_SPEED; if (d < .25f) d = .25f;
    if (armRest[i] > 0 || on[i] + d + .1f > MOVE_LIMIT) { say("T The %s is resting. Try again in a moment.", JOINT[i].name); return false; }
    from[i] = angle[i]; to[i] = target; t0[i] = 0; dur[i] = d; powered[i] = true; return true;
  }
  void armTick(int i, float dt) {
    if (!powered[i]) { armRest[i] = armRest[i] > dt ? armRest[i] - dt : 0; return; }
    if (state == SETUP) return;
    on[i] += dt; t0[i] += dt; int s = i & 1;
    if (state != BENCH) angle[i] = from[i] + (to[i] - from[i]) * smooth(t0[i] / dur[i]);
    bool gripping = i >= FINGERS_R && grip[s] > 0;
    if (raw && i == setupJoint) return;
    if (on[i] >= (gripping ? GRIP_LIMIT : MOVE_LIMIT) - .001f || (!gripping && state != BENCH && t0[i] > dur[i] + .3f && !(i >= ELBOW_R && i <= ELBOW_L && grip[s] > 0))) limpArm(i);
  }
  void arm(int i, float a, int n) {
    if (n < 3 || i < SHOULDER_R || i > ELBOW_L) { say("T Which arm joint?"); return; }
    if (grip[i & 1] > 0) { say("T Open the hand first."); return; }
    if (legs != LIMP && legs != STAND) { say("T Wait until it stands still."); return; }
    move(i, a);
  }
  // A closing hand would grab the body, unless the elbow is bent and the upper arm is not behind it.
  void closeHand(int s, bool full) {
    int e = ELBOW_R + s, f = FINGERS_R + s, t = THUMB_R + s;
    if (grip[s] > 0) { say("T That hand is already closed."); return; }
    if (legs != LIMP && legs != STAND) { say("T Wait until it stands still."); return; }
    if (angle[e] < 55 || angle[SHOULDER_R + s] < 0) { say("T Bend the elbow and bring the arm forward first."); return; }
    if (powered[e] || powered[SHOULDER_R + s]) { say("T Wait until the arm has stopped."); return; }
    if (!store.cal[f].ok || !store.cal[t].ok) { say("T Set up the fingers and thumb first."); return; }
    if (armRest[f] > 0 || armRest[t] > 0) { say("T That hand is resting. Try again in a moment."); return; }
    if (!move(e, angle[e])) return;                                       // lifts a forearm that has sunk
    dur[e] = MOVE_LIMIT; grip[s] = .001f; gripFull[s] = full;
  }
  void gripTick(int s, float dt) {
    if (grip[s] <= 0) return;
    int f = FINGERS_R + s, t = THUMB_R + s; float before = grip[s]; grip[s] += dt;
    if (before < .4f && grip[s] >= .4f) {
      const float goal[2] = {gripFull[s] ? 105.f : 55.f, gripFull[s] ? 25.f : 65.f}; const int j[2] = {f, t};
      for (int k = 0; k < 2; k++) { from[j[k]] = 0; angle[j[k]] = 0; to[j[k]] = goal[k]; t0[j[k]] = on[j[k]] = 0; dur[j[k]] = 1.4f; powered[j[k]] = true; }
    }
    if (grip[s] > .5f && !powered[f] && !powered[t]) { grip[s] = 0; say("T The %s hand let go. It rests now.", s ? "left" : "right"); }
  }
  void openHand(int s) {
    if (grip[s] <= 0) { say("T That hand is open."); return; }
    int f = FINGERS_R + s, t = THUMB_R + s; if (powered[f]) limpArm(f); if (powered[t]) limpArm(t);
    grip[s] = 0; say("T Hand open.");
  }

  // ---- setup: one servo at a time, two seconds at most ---------------------------------------------------
  void edit() {
    if (state != OFF) { say("T Press Stop first."); return; }
    memset(seen, 0, sizeof seen); state = SETUP; enable = false; setupT = 9; say("T Setup. Only one servo moves at a time.");
  }
  void setup(int n, float a, float b) {
    if (n == 1) {
      if (state == SETUP) allOff(OFF);
      return;
    }
    int i = (int)a;
    if (state != SETUP) { say("T Open setup first."); return; }
    if (n < 3 || i < 0 || i >= JOINTS) { say("T Which joint?"); return; }
    if (setupT < 3) { say("T Wait a second."); return; }                   // two seconds on, one second rest
    for (int k = 0; k < JOINTS; k++) powered[k] = false;
    setupJoint = i; setupT = 0; angle[i] = clampf(b, JOINT[i].setLo, JOINT[i].setHi); powered[i] = true; enable = true;
    seen[i] |= fabsf(b - (i == ELBOW_R || i == ELBOW_L ? 90 : 0)) < .5f ? 1 : 2;
  }
  void setupTick(float dt) {
    if (setupT < 9) setupT += dt;
    if (setupT >= MOVE_LIMIT - .001f && setupJoint >= 0) { powered[setupJoint] = false; angle[setupJoint] = restAngle(setupJoint); setupJoint = -1; enable = false; }
  }
  void calibrate(const char *w, int n, float a, float b) {
    int i = (int)a; if (state != SETUP) { say("T Open setup first."); return; }
    if (n < 2 || i < 0 || i >= JOINTS || (n < 3 && w[0] != 'F')) { say("T Which joint?"); return; }
    Cal &c = store.cal[i];
    if (w[0] == 'T') c.trim = clampf(b, -JOINT[i].trimMax, JOINT[i].trimMax);
    else if (w[0] == 'S') c.scale = clampf(b, .7f, 1.4f);
    else if (w[0] == 'F') { c.dir = -c.dir; c.ok = false; c.trim = -c.trim; seen[i] = 0; if (setupJoint == i) { powered[i] = false; } }
    else {
      if (b > .5f && seen[i] != 3) { say("T First move it to the middle and to the test position."); return; }
      c.ok = b > .5f;
    }
    saveNeeded = true; sayCal(i);
  }
  // The shortest times from the test in step 71 of the manual. Half of each is used.
  void setLimits(float w, float s, int n) {
    if (n < 3 || w < 0 || s < 0) { say("T Limits: walk %.0f s, stand %.0f s%s.", walkMax(), standMax(), store.walkLimit > 0 ? "" : " (not measured)"); return; }
    if (state != OFF) { say("T Press Stop first."); return; }
    store.walkLimit = clampf(w / 2, 0, MEASURED_MAX); store.standLimit = clampf(s / 2, 0, MEASURED_MAX); saveNeeded = true;
    say("T Longest times are now half of that: walk %.0f s, stand %.0f s.", walkMax(), standMax());
  }

  // ---- tests from a PC, steps 70 and 71 of the manual -----------------------------------------------------
  bool benchCommand(const char *w, float a, float b, int n) {
    int i = (int)a;
    if (!strcmp(w, "HELP")) {
      say("T JAM 4        moves joint 4 and must let go after 2 seconds");
      say("T FUSE 4 7     same without that rule, up to 2 minutes, knee 4 or 5 with a spare servo only");
      say("T HIPS         walks on the spot, up to 5 minutes");
      say("T STAND        stands, up to 5 minutes");
      say("T LIMITS 60 90 saves your shortest walking and standing times, in seconds");
      say("T Any line stops a test.");
      return true;
    }
    bool jam = !strcmp(w, "JAM"), fuse = !strcmp(w, "FUSE"), hips = !strcmp(w, "HIPS"), stand = !strcmp(w, "STAND");
    if (!jam && !fuse && !hips && !stand) return false;
    if (state != OFF) { say("T Type OFF first."); return true; }
    if (hips || stand) {
      if (!legsReady()) { say("T Set up all leg joints first."); return true; }
      if (!legsReach()) return true;
      state = BENCH; benchKind = hips ? 3 : 4; benchT = 0; enable = true; gaitStride = gaitTurn = 0; steps = hips ? 2 : 0; beginRise(); return true;
    }
    if (n < 2 || i < 0 || i >= JOINTS) { say("T Which joint, 0 to 15?"); return true; }
    if (fuse && ((i != KNEE_R && i != KNEE_L) || n < 3 || (int)b != 7)) { say("T This can ruin the servo. Fit a spare at a knee, then type FUSE 4 7."); return true; }
    state = BENCH; benchKind = fuse ? 2 : 1; benchT = 0; enable = true; raw = fuse; setupJoint = i;
    angle[i] = JOINT[i].setLo + (JOINT[i].setHi - JOINT[i].setLo) * .3f; powered[i] = true; on[i] = 0; return true;
  }
  void benchTick(float dt) {
    benchT += dt;
    if (benchKind <= 2 && setupJoint >= 0) {                                // swings gently, so that a block is felt
      const Joint &j = JOINT[setupJoint]; angle[setupJoint] = j.setLo + (j.setHi - j.setLo) * (.3f + .2f * sinf(benchT * 3));
    }
    if (benchKind == 1 && benchT >= MOVE_LIMIT - .001f) stopBench("the 2 second rule let go");
    else if (benchKind == 2 && benchT >= 120) stopBench("2 minutes are over");
    else if (benchKind >= 3 && benchT >= 300) stopBench("5 minutes are over");
  }
  void stopBench(const char *why) { raw = false; float t = benchT; allOff(OFF); say("T Test ended after %.1f s: %s.", t, why); }

  // ---- last check of every pose, whatever asked for it ----------------------------------------------------
  bool guard() const {
    bool one = state == SETUP || (state == BENCH && benchKind <= 2);
    int count = 0;
    for (int i = 0; i < JOINTS; i++) if (powered[i]) {
      float a = angle[i], lo = one ? JOINT[i].setLo : JOINT[i].lo, hi = one ? JOINT[i].setHi : JOINT[i].hi;
      if (!(a >= lo - .01f && a <= hi + .01f)) return false;
      count++;
    }
    if (one) return count <= 1;
    if (legs != LIMP) {
      float x[2];
      for (int s = 0; s < 2; s++) {
        float h = angle[HIP_R + s] * RPI / 180, k = angle[KNEE_R + s] * RPI / 180;
        x[s] = -THIGH * sinf(h) + SHIN * sinf(k - h);
        if (fabsf(angle[KNEE_R + s] - angle[HIP_R + s] - angle[ANKLE_R + s]) > .5f) return false;   // sole level
      }
      float apart = fabsf(x[0] - x[1]); bool turned = fabsf(angle[TURN_R]) > .3f || fabsf(angle[TURN_L]) > .3f;
      if (apart > (turned ? 16.f : 32.f) + .05f) return false;
    }
    for (int s = 0; s < 2; s++)
      if ((powered[FINGERS_R + s] || powered[THUMB_R + s]) && (angle[ELBOW_R + s] < 55 || angle[SHOULDER_R + s] < 0)) return false;
    return true;
  }
};

// Reads "text*5C" lines, byte by byte. Damaged lines are dropped.
struct Reader {
  char buf[96]; int n = 0; bool plain = false;     // plain: also take typed lines without a checksum
  const char *feed(char ch) {
    if (ch == '\r') return nullptr;
    if (ch != '\n') { if (n < (int)sizeof buf - 1) buf[n++] = ch; else n = sizeof buf; return nullptr; }
    int len = n; n = 0; if (len >= (int)sizeof buf || len < 1) return nullptr;
    buf[len] = 0; char *s = strrchr(buf, '*');
    if (!s) return plain ? buf : nullptr;
    uint8_t c = 0; for (char *p = buf; p < s; p++) c ^= (uint8_t)*p;
    if (strlen(s + 1) != 2 || strspn(s + 1, "0123456789ABCDEF") != 2 || strtol(s + 1, nullptr, 16) != c) return nullptr;
    *s = 0; return buf;
  }
};
}  // namespace robot
