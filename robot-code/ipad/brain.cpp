// Humanoid robot: the iPad's program. All rights reserved, not open source.
// It draws straight to the screen and runs from memory only, so it keeps going when the PC is unplugged.
//   brain [serial port, normally /dev/ttyGS0]        brain --picture NAME.ppm PAGE   (draws one page, for checking)
#include <algorithm>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <vector>
#include "../esp32/humanoid/core.h"
#include "font.h"
using std::string; using namespace robot;

const int W = 768, H = 1024;
const uint32_t BG = 0x0f1c24, CARD = 0x182a35, TEXTC = 0xf2f6f8, SOFT = 0x8fa6b2, TEAL = 0x1f8f86, TEALD = 0x24404b, RED = 0xc62828, AMBER = 0xe0a030, GREEN = 0x3fae6a;
static uint32_t page[W * H];
static double now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

// ---- drawing ------------------------------------------------------------------------------------------------
static void dot(int x, int y, uint32_t c, int a) {
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
  uint32_t &p = page[y * W + x]; uint32_t r = 0;
  for (int s = 0; s < 24; s += 8) { int b = (p >> s) & 255, f = (c >> s) & 255; r |= (uint32_t)(b + (f - b) * (a > 255 ? 255 : a) / 255) << s; }
  p = r;
}
static void box(int x, int y, int w, int h, int r, uint32_t c) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    float dx = i < r ? r - i - .5f : i >= w - r ? i - (w - r) + .5f : 0, dy = j < r ? r - j - .5f : j >= h - r ? j - (h - r) + .5f : 0;
    if (dx > 0 && dy > 0) dot(x + i, y + j, c, (int)((r + .5f - sqrtf(dx * dx + dy * dy)) * 255)); else page[(y + j) * W + x + i] = c;
  }
}
static int width(const Font &f, const string &s) { int w = 0; for (unsigned char c : s) if (c >= 32 && c < 128) w += f.g[c - 32].adv; return w; }
static void text(const Font &f, int x, int y, const string &s, uint32_t c) {
  for (unsigned char ch : s) {
    if (ch < 32 || ch > 127) continue;
    const Glyph &g = f.g[ch - 32];
    for (int j = 0, k = 0; j < g.h; j++) for (int i = 0; i < g.w; i++, k++) { int v = f.px[g.at + k / 2]; v = k & 1 ? v & 15 : v >> 4; dot(x + g.x + i, y + g.y + j, c, v * 17); }
    x += g.adv;
  }
}
static std::vector<string> wrap(const Font &f, const string &s, int w) {
  std::vector<string> out; string line; size_t i = 0;
  while (i < s.size()) { size_t j = s.find(' ', i); if (j == string::npos) j = s.size(); string word = s.substr(i, j - i);
    if (!line.empty() && width(f, line + " " + word) > w) { out.push_back(line); line = word; } else line += (line.empty() ? "" : " ") + word; i = j + 1; }
  if (!line.empty()) out.push_back(line);
  return out;
}

// ---- clothes: full-screen pictures in the simple QOI format, kept in memory ---------------------------------------
struct Outfit { string file, name; std::vector<uint32_t> small; bool bad = false; }; static std::vector<Outfit> outfits;
const int TW = 213, TH = 284;                                                 // size of the small pictures
static uint32_t worn[W * H], other[W * H]; static int wear = -1; static bool dressed = false;
static bool unpack(const string &file, uint32_t *to) {
  FILE *f = fopen(file.c_str(), "rb"); if (!f) return false;
  std::vector<uint8_t> d; uint8_t b[16384]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0 && d.size() < 5000000) d.insert(d.end(), b, b + n); fclose(f);
  auto big = [&](int i) { return (uint32_t)d[i] << 24 | d[i + 1] << 16 | d[i + 2] << 8 | d[i + 3]; };
  if (d.size() < 22 || memcmp(d.data(), "qoif", 4) || big(4) != (uint32_t)W || big(8) != (uint32_t)H || d[12] != 3) return false;
  struct P { uint8_t r, g, b; } seen[64] = {}, p = {0, 0, 0}; size_t i = 14, end = d.size() - 8; int k = 0;
  while (k < W * H) {
    if (i >= end) return false;
    int c = d[i++], run = 1;
    if (c == 0xFF) return false;                                              // pictures here have no see-through parts
    if (c == 0xFE) { if (i + 3 > end) return false; p = {d[i], d[i + 1], d[i + 2]}; i += 3; }
    else if (c < 0x40) p = seen[c];
    else if (c < 0x80) p = {(uint8_t)(p.r + (c >> 4 & 3) - 2), (uint8_t)(p.g + (c >> 2 & 3) - 2), (uint8_t)(p.b + (c & 3) - 2)};
    else if (c < 0xC0) { if (i >= end) return false; int e = d[i++], g = (c & 63) - 32; p = {(uint8_t)(p.r + g - 8 + (e >> 4)), (uint8_t)(p.g + g), (uint8_t)(p.b + g - 8 + (e & 15))}; }
    else run = (c & 63) + 1;
    seen[(p.r * 3 + p.g * 5 + p.b * 7 + 255 * 11) % 64] = p;
    uint32_t v = (uint32_t)p.r << 16 | p.g << 8 | p.b; while (run-- && k < W * H) to[k++] = v;
  }
  return true;
}
static void findClothes(const string &dir) {
  if (DIR *d = opendir(dir.c_str())) { while (dirent *e = readdir(d)) { string n = e->d_name; if (n.size() > 7 && n.substr(n.size() - 4) == ".qoi" && outfits.size() < 48) outfits.push_back({dir + "/" + n, n.substr(3, n.size() - 7), {}}); } closedir(d); }
  std::sort(outfits.begin(), outfits.end(), [](const Outfit &a, const Outfit &b) { return a.file < b.file; });
}
// Makes one small picture at a time, so that the ticking to the robot never waits long.
static bool nextSmall() {
  for (auto &o : outfits) if (!o.bad && o.small.empty()) {
    if (!unpack(o.file, other)) { o.bad = true; return true; }
    o.small.resize(TW * TH);
    for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) { uint32_t r = 0, g = 0, b = 0; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) { uint32_t p = other[(y * H / TH + j) * W + x * W / TW + i]; r += p >> 16 & 255; g += p >> 8 & 255; b += p & 255; } o.small[y * TW + x] = r / 9 << 16 | g / 9 << 8 | b / 9; }
    return true;
  }
  return false;
}

// ---- state --------------------------------------------------------------------------------------------------
struct Status { int state = 0, legs = 0, work = 0, rest = 0, grip[2] = {0, 0}, mask = 0, measured = 0, token = 0; } st;
struct Seen { int dir = 0, ok = 0; float trim = 0, scale = 1; bool known = false; } cal[JOINTS];
static bool linked = false, setupPage = false, rackPage = false; static int rackAt = 0; static double touchedAt = 0; static double movedAt = -9; static double heard = -9, toldAt = -99; static string told = "Hold the robot by the body whenever its legs are on.";
static int joint = 0, pct = -1, heat = 0, port = -1; static bool charging = false, quit = false; static const char *portName = "/dev/ttyGS0";
struct Step { double at; string line; }; static std::vector<Step> script;    // small sequences, such as waving

static string fmt(const char *f, ...) { char b[200]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v); return b; }
static void transmit(const string &s) {
  if (port < 0) return;
  uint8_t c = 0; for (char ch : s) c ^= (uint8_t)ch;
  string l = s + fmt("*%02X\n", c); if (write(port, l.data(), l.size()) < 0 && errno != EAGAIN) { close(port); port = -1; }
}
static void send(const string &s) { if (linked) transmit(s); }               // no commands into a cable where nobody listens
static void openPort() {
  port = open(portName, O_RDWR | O_NOCTTY | O_NONBLOCK); if (port < 0) return;
  termios a; if (tcgetattr(port, &a) == 0) { cfmakeraw(&a); a.c_cflag |= CLOCAL | CREAD; a.c_cflag &= ~HUPCL; tcsetattr(port, TCSANOW, &a); }   // a wire, not a modem
}
static void line(const char *l) {
  if (l[0] == 'S') { Status n; if (sscanf(l, "S %d %d %d %d %d %d %d %d %d", &n.state, &n.legs, &n.work, &n.rest, &n.grip[0], &n.grip[1], &n.mask, &n.measured, &n.token) == 9) {
      if (!linked) transmit("CAL");
      st = n; heard = now(); linked = true; if (st.state != READY) script.clear(); if (setupPage && st.state != SETUP && st.state != OFF) setupPage = false; } }
  else if (l[0] == 'T') { told = l + 2; toldAt = now(); }
  else if (l[0] == 'C') { int i, d, o; float t, s; if (sscanf(l, "C %d %d %f %f %d", &i, &d, &t, &s, &o) == 5 && i >= 0 && i < JOINTS) { cal[i].dir = d; cal[i].trim = t; cal[i].scale = s; cal[i].ok = o; cal[i].known = true; } }
}
static int number(const char *name) { char b[160]; snprintf(b, sizeof b, "/sys/class/power_supply/battery/%s", name); FILE *f = fopen(b, "r"); if (!f) return -1; int v = -1; if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); return v; }
static void battery() { pct = number("capacity"); heat = number("temp") / 10; int c = number("current_now"); charging = c > 0; }

// ---- pages --------------------------------------------------------------------------------------------------
struct Button { int x, y, w, h; string label, line; uint32_t colour; bool on, down; }; static std::vector<Button> buttons; static int held = -1;
static void button(int x, int y, int w, int h, const string &label, const string &cmd, bool on = true, uint32_t colour = TEALD) { buttons.push_back({x, y, w, h, label, cmd, colour, on, false}); }

static const char *EXPECT[8][2] = {
  {"Toes point straight ahead.", "Toes turn 5\x7f to the robot's left."}, {"Thigh is in line with the body.", "Thigh swings 25\x7f forward."},
  {"Shin is in line with the thigh.", "Knee bends: shin goes 30\x7f back."}, {"Sole is square to the shin.", "Toes lift up by 20\x7f."},
  {"Arm hangs straight down.", "Arm swings 30\x7f forward."}, {"Elbow is bent 90\x7f.", "Elbow bends 15\x7f more."},
  {"Fingers are open, cord just tight.", "Fingers begin to curl."}, {"Thumb is open, cord just tight.", "Thumb begins to close."}};
static const float TEST[8][2] = {{0, 5}, {0, 25}, {0, 30}, {0, 20}, {0, 30}, {90, 105}, {0, 30}, {0, 30}};

static void header(const string &title) {
  text(BIG, 36, 22, title, TEXTC);
  string b = pct < 0 ? "" : fmt("iPad %d%%", pct); if (heat > 0) b += fmt("  %d\x7f", heat); text(SMALL, W - 36 - width(SMALL, b), 40, b, heat >= 42 || (pct >= 0 && pct < 15) ? AMBER : SOFT);
}
static void drive() {
  header("Robot");
  static const char *LEGS[] = {"Ready, legs are off", "Legs switch on", "Standing up", "Standing", "Walking", "Sitting down"};
  string big = !linked ? "Robot not connected" : st.state == OFF ? "Servos are off" : st.state == READY ? LEGS[st.legs % 6] : st.state == SETUP ? "Setup" : st.state == BENCH ? "Test from the PC" : "Fault: servos are off";
  bool moving = linked && st.state == READY, still = moving && (st.legs == LIMP || st.legs == STAND), legsOk = (st.mask & 255) == 255; bool rested = st.legs == STAND || (st.rest <= 0 && st.work <= 50);
  box(36, 92, W - 72, 210, 18, CARD); box(60, 122, 22, 22, 11, !linked ? SOFT : st.state == READY ? (st.legs ? GREEN : TEAL) : st.state == FAULT ? RED : SOFT);
  text(BOLD, 98, 114, big, TEXTC);
  string msg = !linked ? "Plug the robot's cable into the iPad and switch the robot on." : heat >= 42 ? "The iPad is hot. Switch off and take it out." : !legsOk && now() - toldAt > 6 ? "The legs are not set up yet. Open Setup first." : told;
  int y = 164; for (auto &l : wrap(TEXT, msg, W - 130)) { if (y > 210) break; text(TEXT, 60, y, l, heat >= 42 ? AMBER : SOFT); y += 36; }
  int w = st.work > 100 ? 100 : st.work < 0 ? 0 : st.work; text(SMALL, 60, 256, st.legs == LIMP && st.rest > 0 ? fmt("Hips rest, %d s", st.rest) : "Hips used", SOFT);
  box(270, 264, 402, 14, 7, BG); if (linked && w > 3) box(270, 264, 402 * w / 100, 14, 7, w > 80 ? RED : w > 50 ? AMBER : TEAL);
  button(274, 322, 220, 96, "Clothes", "@RACK", !outfits.empty());
  if (!moving) button(36, 322, 220, 96, st.state == FAULT ? "Clear fault" : "Start", st.state == FAULT ? "OFF" : "@START", linked && (st.state == OFF || st.state == FAULT), TEAL);
  else if (st.legs == LIMP) button(36, 322, 220, 96, "Stand up", "STAND", legsOk && rested, TEAL);
  else button(36, 322, 220, 96, "Sit down", "SIT", st.legs == STAND || st.legs == WALK, TEAL);
  if (linked) button(512, 322, 220, 96, "Setup", "@SETUP", st.state == OFF); else button(512, 322, 220, 96, "Close", "@QUIT");
  bool walk = still && legsOk && rested && !st.grip[0] && !st.grip[1];
  button(36, 434, 220, 88, "2 steps", "WALK 2", walk); button(274, 434, 220, 88, "4 steps", "WALK 4", walk); button(512, 434, 220, 88, "6 steps", "WALK 6", walk);
  button(36, 538, 339, 88, "Turn left", "TURN 2", walk); button(393, 538, 339, 88, "Turn right", "TURN -2", walk);
  button(36, 642, 220, 88, "Arms down", "@DOWN", still); button(274, 642, 220, 88, "Arms ready", "@FRONT", still); button(512, 642, 220, 88, "Wave", "@WAVE", still);
  for (int s = 0; s < 2; s++) {                                              // the robot's right hand is on the left when you face it
    int x = s ? 393 : 36; const char *n = s ? "Left" : "Right";
    if (st.grip[s]) button(x, 746, 339, 88, string(n) + " hand: open", fmt("OPEN %d", s), moving, TEAL);
    else { button(x, 746, 162, 88, s ? "L fist" : "R fist", fmt("GRIP %d", s), still); button(x + 177, 746, 162, 88, s ? "L pinch" : "R pinch", fmt("HOLD %d", s), still); }
  }
}
static void setupDraw() {
  header("Setup"); const Joint &j = JOINT[joint]; const Seen &c = cal[joint]; int k = joint / 2; bool on = linked && st.state == SETUP;
  int done = 0; for (int i = 0; i < JOINTS; i++) done += (st.mask >> i) & 1;
  button(36, 92, 110, 88, "<", "@PREV"); button(W - 146, 92, 110, 88, ">", "@NEXT");
  string name = j.name; name[0] = (char)(name[0] - 32); text(BOLD, (W - width(BOLD, name)) / 2, 98, name, TEXTC);
  bool ok = (st.mask >> joint) & 1; string s = ok ? fmt("done, %d of 16", done) : fmt("not checked, %d of 16 done", done); text(SMALL, (W - width(SMALL, s)) / 2, 142, s, ok ? GREEN : AMBER);
  box(36, 196, W - 72, 116, 18, CARD); int y = 210; for (auto &l : wrap(TEXT, !on ? "Servos are off. Press Back, then Setup again." : now() - toldAt < 2.5 && told.find("Setup") != 0 ? told : "Hold the robot in the air. One servo moves for 2 seconds, then goes limp.", W - 130)) { text(TEXT, 60, y, l, SOFT); y += 38; }
  auto part = [&](int y0, const char *no, const char *want, const char *label, float a) { text(BOLD, 36, y0, no, TEAL); text(TEXT, 80, y0 + 1, want, TEXTC); button(36, y0 + 44, 332, 84, label, fmt("SETUP %d %g", joint, a), on && now() - movedAt > 3.1, TEAL); };
  part(332, "1", EXPECT[k][0], "Move to middle", TEST[k][0]);
  text(SMALL, 388, 378, fmt("Trim %+.1f\x7f", c.trim), SOFT); button(388, 408, 164, 52, "-", fmt("TRIM %d %.1f", joint, c.trim - 1), on && c.known); button(568, 408, 164, 52, "+", fmt("TRIM %d %.1f", joint, c.trim + 1), on && c.known);
  part(484, "2", EXPECT[k][1], "Move to test", TEST[k][1]);
  text(SMALL, 388, 530, fmt("Size %d%%", (int)lroundf(c.scale * 100)), SOFT); button(388, 560, 164, 52, "-", fmt("SCALE %d %.2f", joint, c.scale - .02f), on && c.known); button(568, 560, 164, 52, "+", fmt("SCALE %d %.2f", joint, c.scale + .02f), on && c.known);
  button(36, 640, 332, 88, "Wrong way: flip", fmt("FLIP %d", joint), on && c.known); button(400, 640, 332, 88, ok ? "Checked" : "Both are right", fmt("OK %d 1", joint), on && !ok, GREEN);
  button(36, 746, 332, 88, "Back", "@BACK"); button(400, 746, 332, 88, "Close program", "@QUIT");
}
static void rack() {
  header("Clothes"); int n = (int)outfits.size(), pages = (n + 5) / 6;
  for (int k = 0; k < 6 && rackAt * 6 + k < n; k++) {
    int i = rackAt * 6 + k, x = 36 + (k % 3) * 242, y = 92 + (k / 3) * 330; const Outfit &o = outfits[i];
    button(x, y, TW, 318, "", fmt("@WEAR%d", i), !o.bad, i == wear ? TEAL : CARD);
  }
  button(36, 760, 220, 80, "Back", "@BACK"); button(274, 760, 220, 80, "<", "@LESS", rackAt > 0); button(512, 760, 220, 80, ">", "@MORE", rackAt + 1 < pages);
}
static void rackPictures() {
  for (int k = 0; k < 6 && rackAt * 6 + k < (int)outfits.size(); k++) {
    int x = 36 + (k % 3) * 242, y = 92 + (k / 3) * 330; const Outfit &o = outfits[rackAt * 6 + k];
    if (!o.small.empty()) for (int j = 0; j < TH - 6; j++) memcpy(page + (y + j + 6) * W + x + 6, &o.small[j * TW + 6], (TW - 12) * 4);
    string s = o.bad ? "can't be read" : o.name; while (width(SMALL, s) > TW - 12 && s.size() > 3) s.pop_back(); text(SMALL, x + (TW - width(SMALL, s)) / 2, y + 288, s, TEXTC);
  }
}
// Whenever servos may be on, a STOP bar stays over the clothes, at the place where STOP always is.
static bool servosMayBeOn() { return st.state == READY || st.state == SETUP || st.state == BENCH; }
static void stopBar() {
  if (!servosMayBeOn()) { buttons.push_back({0, 856, 0, 0, "", "OFF", RED, false, true}); return; }
  box(36, 880, W - 72, 116, 18, RED); text(BIG, (W - width(BIG, "STOP")) / 2, 906, "STOP", TEXTC); buttons.push_back({36, 856, W - 72, 140, "", "OFF", RED, true, true});
}
static void draw() {
  if (dressed) { memcpy(page, worn, sizeof page); buttons.clear(); stopBar(); return; }
  for (auto &p : page) p = BG;
  buttons.clear(); if (setupPage) setupDraw(); else if (rackPage) rack(); else drive();
  buttons.push_back({36, 856, W - 72, 140, "STOP", "OFF", RED, true, true});
  for (size_t i = 0; i < buttons.size(); i++) {
    Button &b = buttons[i]; bool dn = (int)i == held && b.on; uint32_t c = !b.on ? 0x15242d : b.colour; if (dn) c = ((c >> 1) & 0x7f7f7f) + 0x404040;
    box(b.x, b.y, b.w, b.h, 18, c); const Font &f = b.label == "STOP" ? BIG : width(BOLD, b.label) > b.w - 16 ? SMALL : BOLD;
    bool stop = b.label == "STOP"; text(f, b.x + (b.w - width(f, b.label)) / 2, b.y + (stop ? 26 : (b.h - f.size) / 2 - 3), b.label, b.on ? TEXTC : 0x4f6570);
    if (stop && rackPage && !setupPage) rackPictures();
    if (stop) { string s = "servos off at once, the robot goes limp"; text(SMALL, (W - width(SMALL, s)) / 2, b.y + 92, s, TEXTC); }
  }
}
static void press(const Button &b) {
  const string &a = b.line; double t = now();
  if (a == "OFF") { script.clear(); transmit("OFF"); return; }               // also when nothing is heard from the robot
  if (!b.on) return;
  script.clear();
  if (a[0] != '@') { if (a.compare(0, 6, "SETUP ") == 0) movedAt = t; send(a); return; }
  if (a == "@RACK") rackPage = true;
  else if (a == "@LESS") rackAt--;
  else if (a == "@MORE") rackAt++;
  else if (a.compare(0, 5, "@WEAR") == 0) { int i = atoi(a.c_str() + 5); if (unpack(outfits[i].file, worn)) { wear = i; dressed = true; rackPage = false; } else outfits[i].bad = true; }
  else if (a == "@START") send(fmt("START %d", st.token));
  else if (a == "@SETUP") { setupPage = true; transmit("CAL"); send(fmt("EDIT %d", st.token)); }
  else if (a == "@BACK") { if (st.state == SETUP) transmit("OFF"); setupPage = rackPage = false; }
  else if (a == "@PREV") joint = (joint + JOINTS - 1) % JOINTS;
  else if (a == "@NEXT") joint = (joint + 1) % JOINTS;
  else if (a == "@QUIT") { transmit("OFF"); quit = true; }
  else if (a == "@DOWN") script = {{t, "ARM 8 0"}, {t + .15, "ARM 9 0"}, {t + .3, "ARM 10 30"}, {t + .45, "ARM 11 30"}};
  else if (a == "@FRONT") script = {{t, "ARM 8 15"}, {t + .15, "ARM 9 15"}, {t + .3, "ARM 10 90"}, {t + .45, "ARM 11 90"}};
  else if (a == "@WAVE") script = {{t, "ARM 8 78"}, {t + 1.2, "ARM 10 100"}, {t + 1.9, "ARM 10 72"}, {t + 2.4, "ARM 10 100"}, {t + 4.6, "ARM 8 0"}, {t + 5.4, "ARM 10 60"}};
}

// ---- screen and touch -----------------------------------------------------------------------------------------
// The clothes slide sideways to the next ones. While servos may be on they change at once, so that STOP and the ticking never wait.
static int neighbour(int dir) { int n = (int)outfits.size(); for (int k = 1; k <= n; k++) { int i = ((wear + dir * k) % n + n) % n; if (!outfits[i].bad) return i; } return wear; }
static void show();
static void slide(int dir) {
  int i = neighbour(dir); if (i == wear) return;
  if (linked) transmit("P");
  if (!unpack(outfits[i].file, other)) { outfits[i].bad = true; return; }
  double t = now(), u;
  while (!servosMayBeOn() && (u = (now() - t) / .3) < 1) {
    int s = (int)(W * smooth((float)u)); if (s < 1) s = 1;
    for (int y = 0; y < H; y++) { uint32_t *p = page + y * W;
      if (dir > 0) { memcpy(p, worn + y * W + s, (W - s) * 4); memcpy(p + W - s, other + y * W, s * 4); }
      else { memcpy(p, other + y * W + W - s, s * 4); memcpy(p + s, worn + y * W, (W - s) * 4); } }
    buttons.clear(); stopBar(); show();
  }
  memcpy(worn, other, sizeof worn); wear = i;
}
static uint8_t *fb = nullptr; static int stride = 0, vt = -1, oldVt = 0; static fb_var_screeninfo vi;
static bool openScreen() {
  int f = open("/dev/fb0", O_RDWR); if (f < 0) return false; fb_fix_screeninfo fi;
  if (ioctl(f, FBIOGET_VSCREENINFO, &vi) || ioctl(f, FBIOGET_FSCREENINFO, &fi) || vi.bits_per_pixel != 32 || (int)vi.xres != W || (int)vi.yres != H) return false;
  stride = fi.line_length; fb = (uint8_t *)mmap(nullptr, stride * H, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); if (fb == MAP_FAILED) return false;
  vt = open("/dev/tty9", O_RDWR | O_NOCTTY); vt_stat v; if (vt >= 0 && ioctl(vt, VT_GETSTATE, &v) == 0) {
    oldVt = v.v_active; const char *note = "/tmp/robot-desktop";              // a restarted copy finds its own screen in front, so the desktop's number is noted
    if (oldVt != 9) { if (FILE *n = fopen(note, "w")) { fprintf(n, "%d", oldVt); fclose(n); } }
    else { oldVt = 1; if (FILE *n = fopen(note, "r")) { if (fscanf(n, "%d", &oldVt) != 1) oldVt = 1; fclose(n); } }
    ioctl(vt, VT_ACTIVATE, 9); ioctl(vt, VT_WAITACTIVE, 9); ioctl(vt, KDSETMODE, KD_GRAPHICS); }
  return true;
}
static void closeScreen() { if (vt >= 0) { ioctl(vt, KDSETMODE, KD_TEXT); if (oldVt) { ioctl(vt, VT_ACTIVATE, oldVt); ioctl(vt, VT_WAITACTIVE, oldVt); } } }
static void show() {
  static uint32_t row[W];
  for (int y = 0; y < H; y++) {
    const uint32_t *s = page + y * W;
    if (vi.red.offset == 16 && vi.blue.offset == 0) { for (int x = 0; x < W; x++) row[x] = s[x] | 0xff000000; }
    else for (int x = 0; x < W; x++) row[x] = 0xff000000 | (s[x] >> 16 & 255) << vi.red.offset | (s[x] >> 8 & 255) << vi.green.offset | (s[x] & 255) << vi.blue.offset;
    memcpy(fb + y * stride, row, sizeof row);
  }
}
static int openTouch(input_absinfo &ax, input_absinfo &ay) {
  for (int i = 0; i < 8; i++) { int f = open(fmt("/dev/input/event%d", i).c_str(), O_RDWR | O_NONBLOCK); if (f < 0) continue;
    if (ioctl(f, EVIOCGABS(ABS_X), &ax) == 0 && ioctl(f, EVIOCGABS(ABS_Y), &ay) == 0 && ax.maximum > ax.minimum) { if (!getenv("ROBOT_TEST")) ioctl(f, EVIOCGRAB, 1); return f; } close(f); }
  return -1;
}
static void onSignal(int) { quit = true; }

int main(int argc, char **argv) {
  if (argc == 4 && !strcmp(argv[1], "--picture")) {
    pct = 76; heat = 31; int k = atoi(argv[3]); linked = k > 0; st.state = k == 1 ? OFF : k == 4 ? SETUP : READY; st.legs = k == 3 ? WALK : LIMP; st.mask = k == 1 ? 0 : k == 4 ? 7 : 0xffff; st.work = k == 3 ? 62 : 20; st.grip[1] = k == 2; setupPage = k == 4; findClothes("clothes"); if (k >= 5) { st.state = k == 7 ? READY : OFF; while (nextSmall()) {} wear = 2; rackPage = k == 5; if (k > 5) dressed = unpack(outfits[k == 7 ? 7 : 2].file, worn); } joint = 3; cal[3].known = true; cal[3].trim = -3;
    draw(); FILE *f = fopen(argv[2], "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (uint32_t p : page) { fputc(p >> 16 & 255, f); fputc(p >> 8 & 255, f); fputc(p & 255, f); } fclose(f); return 0;
  }
  if (argc > 1) portName = argv[1];
  signal(SIGTERM, onSignal); signal(SIGINT, onSignal); signal(SIGHUP, SIG_IGN); signal(SIGPIPE, SIG_IGN);
  if (!openScreen()) { fprintf(stderr, "no screen\n"); return 1; }
  mlockall(MCL_CURRENT | MCL_FUTURE);                                         // stays in memory
  input_absinfo ax, ay; int touch = openTouch(ax, ay); if (touch < 0) { closeScreen(); fprintf(stderr, "no touch\n"); return 1; }
  findClothes(argc > 2 ? argv[2] : "/root/clothes"); int downX = 0, downY = 0;
  Reader in; int tx = 0, ty = 0, mx = -1, my = -1; bool stopped = false; bool finger = false, was = false, dirty = true; double ping = 0, drawn = 0, slow = -99, tried = -9;
  // The screen only reports what changes, so begin with where it was touched last.
  tx = (int)((ax.value - ax.minimum) * (long)W / (ax.maximum - ax.minimum + 1)); ty = (int)((ay.value - ay.minimum) * (long)H / (ay.maximum - ay.minimum + 1));
  while (!quit) {
    double t = now();
    if (port < 0 && t - tried > 1) { tried = t; openPort(); }
    if (linked && t - heard > 1) { linked = false; script.clear(); dirty = true; }
    if (t - ping >= .2) { ping = t; transmit(linked ? "P" : "HELLO"); }       // comes from this same loop: if the screen hangs, the robot stops
    while (!script.empty() && script[0].at <= t) { send(script[0].line); script.erase(script.begin()); }
    if (t - slow > 5) { slow = t; battery(); dirty = true; }
    if (!finger && nextSmall() && rackPage) dirty = true;
    if (dressed && (heat >= 42 || st.state == FAULT || (!linked && servosMayBeOn()))) { dressed = false; dirty = true; }     // something needs a look
    else if (!dressed && wear >= 0 && !finger && !setupPage && !rackPage && t - touchedAt > 30 && heat < 42 && st.state != FAULT && (linked || !servosMayBeOn())) { dressed = true; dirty = true; }
    if (dirty && t - drawn > .05) { draw(); show(); drawn = now(); dirty = false; }
    pollfd p[2] = {{touch, POLLIN, 0}, {port, POLLIN, 0}}; poll(p, port >= 0 ? 2 : 1, 20);
    input_event e; while (read(touch, &e, sizeof e) == (ssize_t)sizeof e) {
      if (e.type == EV_ABS && e.code == ABS_X) tx = (int)((e.value - ax.minimum) * (long)W / (ax.maximum - ax.minimum + 1));
      else if (e.type == EV_ABS && e.code == ABS_Y) ty = (int)((e.value - ay.minimum) * (long)H / (ay.maximum - ay.minimum + 1));
      else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_X) mx = (int)((e.value - ax.minimum) * (long)W / (ax.maximum - ax.minimum + 1));
      else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_Y) my = (int)((e.value - ay.minimum) * (long)H / (ay.maximum - ay.minimum + 1));
      else if (e.type == EV_KEY && e.code == BTN_TOUCH) finger = e.value;
      else if (e.type == EV_SYN && e.code == SYN_REPORT) {
        int over = -1; for (size_t i = 0; i < buttons.size(); i++) { Button &b = buttons[i]; if (tx >= b.x && tx < b.x + b.w && ty >= b.y && ty < b.y + b.h) over = (int)i; }
        if (finger && !stopped && !buttons.empty()) {                         // STOP also works by sliding onto it, or with a second finger
          Button &b = buttons.back(); auto on = [&](int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; };
          if (on(tx, ty) || on(mx, my)) { stopped = true; press(b); held = (int)buttons.size() - 1; was = finger; dirty = true; mx = my = -1; continue; }
        }
        mx = my = -1; touchedAt = now();
        if (dressed && !stopped) {                                            // a swipe changes the clothes, a tap brings the buttons
          if (finger && !was) { downX = tx; downY = ty; }
          else if (!finger && was) { int d = tx - downX; if (abs(d) > 90 && abs(d) > abs(ty - downY)) slide(d < 0 ? 1 : -1); else if (abs(d) < 40 && abs(ty - downY) < 40) dressed = false; }
          held = -1; was = finger; dirty = true; continue;
        }
        if (!finger) stopped = false;
        if (finger && !was) { held = over; if (held >= 0 && buttons[held].down) press(buttons[held]); dirty = true; }     // STOP acts at the first touch
        else if (!finger && was) { if (held >= 0 && held == over && !buttons[held].down) press(buttons[held]); held = -1; dirty = true; }
        was = finger;
      }
    }
    if (port >= 0) { char b[256]; ssize_t n; while ((n = read(port, b, sizeof b)) > 0) for (ssize_t i = 0; i < n; i++) if (const char *l = in.feed(b[i])) { line(l); dirty = true; }
      if (n < 0 && errno != EAGAIN && errno != EINTR) { close(port); port = -1; } }
  }
  transmit("OFF"); closeScreen(); return 0;
}
