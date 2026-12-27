// Runs the robot's real drawText / drawCountdown / orbitStep (pulled out of src/main.cpp by awk) against a fake
// screen that records every print, and checks every lit pixel stays on the screen at all 8 drift positions.
// Build: g++ -O2 -std=c++17 -DSW=600 -DSH=450 -DMONO=0 draw_test.cpp
#include <cstdio>
#include <cstdint>
#include <string>
#include <random>
#include <algorithm>
using std::min; using std::max;
struct String {
  std::string s;
  String() {} String(const char *c) : s(c) {} String(const std::string &x) : s(x) {} String(long v) : s(std::to_string(v)) {}
  String(int v) : s(std::to_string(v)) {}
  unsigned length() const { return s.size(); }
  char operator[](unsigned i) const { return s[i]; }
  String substring(unsigned a) const { return a >= s.size() ? String() : String(s.substr(a)); }
  String substring(unsigned a, unsigned b) const { if (b > s.size()) b = s.size(); return a >= b ? String() : String(s.substr(a, b - a)); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(char c) { s += c; return *this; }
  friend String operator+(const String &a, const String &b) { return String(a.s + b.s); }
  friend String operator+(const char *a, const String &b) { return String(std::string(a) + b.s); }
};
#define SCREEN_W SW
#define SCREEN_H SH
#define SCREEN_MONO MONO
long fails = 0, prints = 0; const char *ctx = "";
struct Gfx {
  int cx = 0, cy = 0, sz = 1;
  void fillScreen(int) {} void setTextColor(int) {} void setTextWrap(bool) {}
  void setTextSize(int s) { sz = s; } void setCursor(int x, int y) { cx = x; cy = y; }
  void print(const String &t) {
    prints++;
    if (!t.length()) return;
    int x1 = cx + (int)t.length() * 6 * sz - sz - 1, y1 = cy + 7 * sz - 1;
    if (cx < 0 || cy < 0 || x1 > SCREEN_W - 1 || y1 > SCREEN_H - 1) {
      if (fails++ < 8) printf("  FAIL %s: '%.30s' size %d at (%d,%d)-(%d,%d)\n", ctx, t.s.c_str(), sz, cx, cy, x1, y1);
    }
    cx += t.length() * 6 * sz;
  }
} G, *gfx = &G;
String message; String cdLabel; long fakeDays = 0;
long daysLeft() { return fakeDays; }
#include "orbit_fn.inc"
#include "drawtext_fn.inc"
#include "countdown_fn.inc"

int main() {
  static const int P[8][2] = {{0, 0}, {3, 0}, {3, 3}, {0, 3}, {-3, 3}, {-3, 0}, {-3, -3}, {0, -3}};
  // orbitStep: nothing in the first two minutes, then one step per 120 s, through 4 millis() wraps
  long ofail = 0; int steps = 0; uint64_t prev = 0, gmin = ~0ull, gmax = 0;
  for (uint64_t ms = 0; ms < 4ull * 4294967296ull; ms += 997) {       // 4 wraps of millis(), sampled like a busy loop
    if (orbitStep((uint32_t)ms)) {
      steps++; int k = steps & 7; if (orbX != P[k][0] || orbY != P[k][1]) ofail++;
      if (steps > 1) { gmin = min(gmin, ms - prev); gmax = max(gmax, ms - prev); } else if (ms < 120000) ofail++;
      prev = ms;
    }
  }
  printf("orbit: %d steps over 4 millis() wraps; gap between steps %llu..%llu ms (want 120000..120996); %ld wrong\n",
         steps, (unsigned long long)gmin, (unsigned long long)gmax, ofail);
  if (gmin < 120000 || gmax > 120000 + 996) ofail++;

  std::mt19937 r(11);
  const char *al = "abcdefghijklmnopqrstuvwxyz!?.";
  int lens[] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 14, 20, 40, 90, 150};
  for (int o = 0; o < 8; o++) {
    orbX = P[o][0]; orbY = P[o][1];
    ctx = "text";
    for (int n = 1; n <= 600; n++) {
      message = String(std::string(n, 'w')); drawText();
      std::string ab; while ((int)ab.size() < n) ab += "ab "; message = String(ab.substr(0, n)); drawText();
      message = String(std::string(min(n, 40), '\n') + "x"); drawText();
    }
    for (int k = 0; k < 4000; k++) {
      int n = 1 + r() % 600; std::string s;
      while ((int)s.size() < n) { int L = lens[r() % 14]; for (int i = 0; i < L; i++) s += al[r() % 29]; s += (r() % 5 == 0) ? '\n' : ' '; }
      message = String(s.substr(0, n)); drawText();
    }
    ctx = "countdown";
    for (long d = -1; d < 10000; d++) for (int L = 0; L <= 24; L += 24) { fakeDays = d; cdLabel = String(std::string(L, 'x')); drawCountdown(); }
  }
  printf("board %dx%d mono=%d: %ld prints checked, %ld off-screen, orbit faults %ld\n", SCREEN_W, SCREEN_H, MONO, prints, fails, ofail);
  return (fails || ofail) ? 1 : 0;
}
