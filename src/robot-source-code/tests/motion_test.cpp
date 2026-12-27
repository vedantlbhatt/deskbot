// Host test of the head-motion code (struct Axis .. runGesture, cut from ../deskbot/main.cpp into motion_fn.inc at build time).
// Checks, for every pulse the code would send to a servo:
//   1. it is 0 (servo let go) or inside 500..2500 us,
//   2. it never asks for an angle outside the limits the 3D model was checked for (turn +-60, nod -18..+30 on BOARD 2/3),
//   3. speed and acceleration stay inside the limits used in the tipping calculation,
//   4. the head always arrives, never overshoots, and survives hostile input (nan, inf, huge numbers, long stalls of the loop).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <vector>
using std::isnan; using std::isfinite;
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))   // the Arduino macro, word for word
#include "../deskbot/config.h"
struct Preferences {};
static uint32_t nowMs;
static uint32_t millis() { return nowMs; }
struct Write { int ch; uint32_t duty; };
static std::vector<Write> writes;
static void ledcSetup(int, int, int) {}
static void ledcAttachPin(int, int) {}
static void ledcWrite(int ch, uint32_t duty) { writes.push_back({ch, duty}); }
#define ESP_ARDUINO_VERSION_MAJOR 2
#include "motion_fn.inc"

static int fails = 0; static long checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (fails < 25) { printf("FAIL: " __VA_ARGS__); printf("\n"); } fails++; } } while (0)

static const float US_PER_DEG = (SERVO_MAX_US - SERVO_MIN_US) / 180.0f;
static float lastUs[2] = {0, 0};
// check every pulse written since the last call
static float lastDeg[2] = {NAN, NAN}, worstJump = 0;
static void audit(const char *what) {
  for (auto &w : writes) {
    Axis &a = (w.ch == 0) ? pan : nod;
    if (w.duty == 0) continue;
    float us = w.duty * 20000.0f / ((1u << PWM_BITS) - 1);
    CHECK(us >= SERVO_MIN_US - 2 && us <= SERVO_MAX_US + 2, "%s: pulse %.0f us out of range (ch %d)", what, us, w.ch);
    float deg = (us - 1500.0f - a.trimUs) / US_PER_DEG; if (a.inverted) deg = -deg;
    float lo = (w.ch == 0) ? -PAN_LIMIT_DEG : -NOD_LIMIT_DOWN_DEG, hi = (w.ch == 0) ? PAN_LIMIT_DEG : NOD_LIMIT_UP_DEG;
    bool railed = false;                                                 // trim is limited to +-TRIM_MAX_US so a pulse never reaches the end of the range
    CHECK(us > SERVO_MIN_US + 0.5f && us < SERVO_MAX_US - 0.5f, "%s: ch %d pulse %.0f at the end of the range (trim %d)", what, w.ch, us, a.trimUs);
    CHECK(railed ? (deg >= lo - 37 && deg <= hi + 37) : (deg >= lo - 0.3f && deg <= hi + 0.3f), "%s: ch %d asks %.2f deg, limits %.0f..%.0f (pulse %.0f, trim %d)", what, w.ch, deg, lo, hi, us, a.trimUs);
    lastUs[w.ch] = us;
    if (!std::isnan(lastDeg[w.ch])) { float j = fabsf(deg - lastDeg[w.ch]); if (!(a.trimUs != 0 && false)) worstJump = std::max(worstJump, j); }
    lastDeg[w.ch] = deg;
  }
  writes.clear();
  CHECK(std::isfinite(pan.pos) && std::isfinite(nod.pos) && std::isfinite(pan.vel) && std::isfinite(nod.vel) && std::isfinite(pan.target) && std::isfinite(nod.target),
        "%s: state not finite (pan %.1f/%.1f/%.1f nod %.1f/%.1f/%.1f)", what, pan.pos, pan.vel, pan.target, nod.pos, nod.vel, nod.target);
  CHECK(pan.pos >= -PAN_LIMIT_DEG - 0.01f && pan.pos <= PAN_LIMIT_DEG + 0.01f, "%s: pan position %.2f outside limits", what, pan.pos);
  CHECK(nod.pos >= -NOD_LIMIT_DOWN_DEG - 0.01f && nod.pos <= NOD_LIMIT_UP_DEG + 0.01f, "%s: nod position %.2f outside limits", what, nod.pos);
  CHECK(fabsf(pan.vel) <= MAX_SPEED_DPS + 0.01f && fabsf(nod.vel) <= MAX_SPEED_DPS + 0.01f, "%s: speed over the limit", what);
}
static void reset() { lastDeg[0] = lastDeg[1] = NAN; pan = {PIN_PAN, 0, PAN_LIMIT_DEG, 0, 0, 0, 0, false, false, 0}; nod = {PIN_NOD, 1, NOD_LIMIT_DEG, 0, 0, 0, 0, false, false, 0}; gSteps = nullptr; writes.clear(); }
static float worstStepAcc = 0;
static void tick(float dtMs) {     // what loop() does every 20 ms
  nowMs += (uint32_t)dtMs; float dt = dtMs / 1000.0f;
  float pv = pan.vel, nv = nod.vel;
  runGesture();
  stepAxis(pan, dt, true);
  stepAxis(nod, dt, NOD_HOLD ? false : fabsf(nod.pos) <= NOD_RELEASE_WINDOW_DEG);
  // the code's own rules for the step it just took: a restart (hold-up, or a step too long for the servo to have kept up)
  // starts from rest; a step longer than 0.1 s is taken as 0.1 s. Nothing else is exempt: pv is the speed really commanded before.
  if (pan.restarted) pv = 0;
  if (nod.restarted) nv = 0;
  if (fabsf(pan.usedDt - nod.usedDt) > 1e-6f) { float a1 = fabsf(pan.vel - pv) / pan.usedDt, a2 = fabsf(nod.vel - nv) / nod.usedDt; float acc = std::max(a1, a2); worstStepAcc = std::max(worstStepAcc, acc);
    CHECK(acc <= MAX_ACCEL_DPS2 * 1.01f, "acceleration %.0f deg/s2 in one step (axes used different step lengths)", acc); return; }
  dt = pan.usedDt;
  if (dt > 0 && std::isfinite(pv) && std::isfinite(nv)) { float acc = std::max(fabsf(pan.vel - pv), fabsf(nod.vel - nv)) / dt; worstStepAcc = std::max(worstStepAcc, acc);
    CHECK(acc <= MAX_ACCEL_DPS2 * 1.01f, "acceleration %.0f deg/s2 in one step (dt %.0f ms; pan %.1f->%.1f nod %.1f->%.1f)", acc, dtMs, pv, pan.vel, nv, nod.vel); }
}
static uint32_t rs = 12345; static uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float frand(float a, float b) { return a + (b - a) * (rnd() % 100001) / 100000.0f; }

int main() {
  // A. every start/target pair on a grid: arrives, in a sensible time, never passes the target, speed and acceleration within limits
  int moves = 0; float worstT = 0, worstAcc = 0, worstOver = 0;
  for (int ax = 0; ax < 2; ax++) {
    float lo = ax == 0 ? -PAN_LIMIT_DEG : -NOD_LIMIT_DOWN_DEG, hi = ax == 0 ? PAN_LIMIT_DEG : NOD_LIMIT_UP_DEG;
    for (float from = lo; from <= hi + 0.01f; from += 3) for (float to = lo; to <= hi + 0.01f; to += 3) {
      reset(); nowMs = 1000; Axis &a = ax == 0 ? pan : nod;
      a.pos = a.target = from; setTarget(a, to); float t = 0, prevV = 0; bool arrived = false; float dir = to >= from ? 1 : -1;
      for (int i = 0; i < 500; i++) {
        tick(20); t += 0.02f; audit("grid");
        float acc = fabsf(a.vel - prevV) / 0.02f; prevV = a.vel;
        worstAcc = std::max(worstAcc, acc);            // the arriving step counts too
        worstOver = std::max(worstOver, (a.pos - to) * dir);
        if (a.pos == to && a.vel == 0) { arrived = true; break; }
      }
      CHECK(arrived, "grid: axis %d never arrived %.0f -> %.0f", ax, from, to);
      worstT = std::max(worstT, t); moves++;
    }
  }
  CHECK(worstOver <= 0.0001f, "grid: passed the target by %.3f deg", worstOver);
  CHECK(worstAcc <= MAX_ACCEL_DPS2 * 1.01f, "grid: acceleration %.0f over the limit %.0f while moving", worstAcc, (double)MAX_ACCEL_DPS2);
  printf("A grid: %d moves, slowest %.2f s, largest acceleration incl. the stop %.0f deg/s2 (limit %.0f), overshoot %.4f deg\n", moves, worstT, worstAcc, (double)MAX_ACCEL_DPS2, worstOver);

  // B. the four gestures, started from every corner of the range
  const Step *G[] = {G_YES, G_NO, G_HELLO, G_LOVE}; int GN[] = {5, 5, 4, 6}; const char *GNm[] = {"yes", "no", "hello", "love"};
  for (int g = 0; g < 4; g++) for (int c = 0; c < 4; c++) {
    reset(); nowMs = 5000;
    pan.pos = pan.target = (c & 1) ? PAN_LIMIT_DEG : -PAN_LIMIT_DEG; nod.pos = nod.target = (c & 2) ? NOD_LIMIT_UP_DEG : -NOD_LIMIT_DOWN_DEG;
    startGesture(G[g], GN[g]); float pmin = 1e9, pmax = -1e9, nmin = 1e9, nmax = -1e9;
    for (int i = 0; i < 400; i++) { tick(20); audit(GNm[g]); pmin = std::min(pmin, pan.pos); pmax = std::max(pmax, pan.pos); nmin = std::min(nmin, nod.pos); nmax = std::max(nmax, nod.pos); }
    // the gesture's shape: every swing reaches the angle in its table, whatever the starting point
    for (int k = 0; k < GN[g]; k++) {
      if (!std::isnan(G[g][k].pan)) CHECK(pmin <= G[g][k].pan + 0.01f && pmax >= G[g][k].pan - 0.01f, "gesture %s from corner %d never reached turn %.0f", GNm[g], c, G[g][k].pan);
      if (!std::isnan(G[g][k].nod)) CHECK(nmin <= G[g][k].nod + 0.01f && nmax >= G[g][k].nod - 0.01f, "gesture %s from corner %d never reached nod %.0f", GNm[g], c, G[g][k].nod);
    }
    CHECK(gSteps == nullptr, "gesture %s never finished", GNm[g]);
    CHECK(pan.vel == 0 && nod.vel == 0, "gesture %s: still moving after 8 s", GNm[g]);
  }
  for (int g = 0; g < 4; g++) for (int per = 20; per <= 100; per += 10) {
    reset(); nowMs = 5000; startGesture(G[g], GN[g]); float pmin = 1e9, pmax = -1e9, nmin = 1e9, nmax = -1e9; uint32_t t0 = nowMs;
    for (int i = 0; i < 4000 && gSteps; i++) { tick(per + (rnd() % 7)); audit(GNm[g]); pmin = std::min(pmin, pan.pos); pmax = std::max(pmax, pan.pos); nmin = std::min(nmin, nod.pos); nmax = std::max(nmax, nod.pos); }
    for (int k = 0; k < GN[g]; k++) {
      if (!std::isnan(G[g][k].pan)) CHECK(pmin <= G[g][k].pan + 0.01f && pmax >= G[g][k].pan - 0.01f, "gesture %s at %d ms loop never reached turn %.0f", GNm[g], per, G[g][k].pan);
      if (!std::isnan(G[g][k].nod)) CHECK(nmin <= G[g][k].nod + 0.01f && nmax >= G[g][k].nod - 0.01f, "gesture %s at %d ms loop never reached nod %.0f", GNm[g], per, G[g][k].nod);
    }
    if (per == 20 || per == 60) printf("   %s at a %d ms loop: %.2f s, turn %.1f..%.1f, nod %.1f..%.1f\n", GNm[g], per, (nowMs - t0) / 1000.0, pmin, pmax, nmin, nmax);
  }
  printf("B gestures: 16 runs from the corners + 36 at loop periods 20..100 ms, every swing reaches its angle\n");

  // C. hostile input: nan, inf, huge, with random trims, inverted servos and a loop that sometimes stalls
  const float nasty[] = {NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 1e9f, -1e9f, 0.0f, -0.0f, 3.4e38f, 1e-40f, 59.99f, 60.01f, -18.01f, 30.01f};
  long steps = 0;
  for (int run = 0; run < 4000; run++) {
    reset(); nowMs = 1000 + rnd() % 100000;
    if (run % 7 == 0) nowMs = 0xFFFFF000u + rnd() % 4000;                  // the 49-day rollover of the millisecond clock
    if (run % 7 == 1) nowMs = 0x80000000u + rnd() % 400000000u;            // 24.9 to 29 days: signed comparisons of the clock go negative
    pan.trimUs = (int)frand(-TRIM_MAX_US, TRIM_MAX_US); nod.trimUs = (int)frand(-TRIM_MAX_US, TRIM_MAX_US);
    pan.inverted = rnd() & 1; nod.inverted = rnd() & 1;
    for (int i = 0; i < 300; i++) {
      uint32_t k = rnd() % 100;
      if (k < 6) setTarget(rnd() & 1 ? pan : nod, nasty[rnd() % (sizeof nasty / sizeof nasty[0])]);
      else if (k < 14) setTarget(rnd() & 1 ? pan : nod, frand(-200, 200));
      else if (k < 16) { int gi = rnd() % 4; startGesture(G[gi], GN[gi]); }
      else if (k < 17) { pan.trimUs = (int)frand(-TRIM_MAX_US, TRIM_MAX_US); pan.driving = true; pan.arrivedAt = 0; }
      else if (k < 30) { Axis &a = rnd() & 1 ? pan : nod; setTarget(a, a.pos + frand(-3, 3) + a.vel * frand(0, 0.3f)); }   // new target just ahead of (or behind) a moving head
      float dt = 20; uint32_t j = rnd() % 200;
      if (j == 0) dt = 0; else if (j == 1) dt = 2500; else if (j == 2) dt = 12000; else if (j < 10) dt = frand(1, 300);
      tick(dt); audit("fuzz"); steps++;
    }
    // then leave it alone: it must come to rest on a finite target
    for (int i = 0; i < 400; i++) { tick(20); audit("fuzz-settle"); }
    CHECK(pan.vel == 0 && nod.vel == 0 && pan.pos == pan.target && nod.pos == nod.target, "fuzz run %d: did not come to rest", run);
  }
  printf("C hostile input: 4000 runs, %ld steps\n", steps);

  // D. the nod servo is never let go on the big-screen heads; the turn servo is let go 1.5 s after arriving
  reset(); nowMs = 1000; setTarget(pan, 40); setTarget(nod, 20); bool nodZero = false, panZero = false; uint32_t panArr = 0, panRel = 0;
  for (int i = 0; i < 600; i++) {
    tick(20);
    for (auto &w : writes) { if (w.ch == 1 && w.duty == 0) nodZero = true; if (w.ch == 0 && w.duty == 0 && !panZero) { panZero = true; panRel = nowMs; } }
    if (!panArr && pan.pos == 40 && pan.vel == 0) panArr = nowMs;
    audit("hold");
  }
  if (NOD_HOLD) CHECK(!nodZero, "nod servo was let go on a heavy head");
  CHECK(panZero && panRel - panArr >= IDLE_RELEASE_MS && panRel - panArr <= IDLE_RELEASE_MS + 60, "turn servo let go after %u ms, expected %d", panRel - panArr, IDLE_RELEASE_MS);
  printf("D hold: nod servo let go = %s (%s), turn servo let go %u ms after arriving\n", nodZero ? "yes" : "no", NOD_HOLD ? "big-screen head: must be no" : "light head: released only near level, here it sits at 20", panRel - panArr);

  // E. a new target lands just ahead of a head moving at full speed, from every speed and gap
  int eRuns = 0;
  for (float gap = 0.2f; gap < 20; gap += 0.4f) for (int ph = 0; ph < 30; ph++) {
    reset(); nowMs = 1000; pan.pos = pan.target = -60; setTarget(pan, 60);
    for (int i = 0; i < ph + 5; i++) tick(20);
    setTarget(pan, pan.pos + gap);
    for (int i = 0; i < 300; i++) { tick(20); audit("retarget"); }
    CHECK(pan.vel == 0 && pan.pos == pan.target, "retarget gap %.1f did not settle", gap); eRuns++;
  }
  // F. full turn with the largest trim allowed, both ways, both senses
  for (int sgn = -1; sgn <= 1; sgn += 2) for (int inv = 0; inv < 2; inv++) {
    reset(); nowMs = 1000; pan.trimUs = sgn * TRIM_MAX_US; nod.trimUs = sgn * TRIM_MAX_US; pan.inverted = nod.inverted = inv;
    setTarget(pan, 60); setTarget(nod, 30); for (int i = 0; i < 200; i++) { tick(20); audit("trim"); }
    setTarget(pan, -60); setTarget(nod, -18); for (int i = 0; i < 200; i++) { tick(20); audit("trim"); }
  }
  // G. reversing a servo while the head is away from centre: the pulse must not jump
  for (float at = -60; at <= 60; at += 10) {
    reset(); nowMs = 1000; setTarget(pan, at); for (int i = 0; i < 100; i++) tick(20);
    int before = angleToUs(pan, pan.pos); setInverted(pan, !pan.inverted); int after = angleToUs(pan, pan.pos);
    CHECK(abs(before - after) <= 1, "reversing at %.0f deg moved the pulse %d -> %d", at, before, after);
    writes.clear(); for (int i = 0; i < 200; i++) { tick(20); audit("reverse"); }
    CHECK(pan.pos == pan.target && pan.vel == 0, "after reversing at %.0f the head did not settle", at);
  }
  // H. a loop that is steadily slow (150, 260, 400 ms) must still finish a full turn, and a single 3 s hold-up must restart from rest
  for (int per : {150, 260, 400}) {
    reset(); nowMs = 1000; for (int i = 0; i < 20; i++) tick(per);
    setTarget(pan, 60); uint32_t t0 = nowMs; int i = 0; for (; i < 2000 && !(pan.pos == 60 && pan.vel == 0); i++) { tick(per); audit("slow loop"); }
    CHECK(pan.pos == 60, "a steady %d ms loop never finished a 60 degree turn", per);
    printf("   steady %d ms loop: 60 degree turn in %.1f s\n", per, (nowMs - t0) / 1000.0);
  }
  { reset(); nowMs = 1000; for (int i = 0; i < 50; i++) tick(20); setTarget(pan, 60); for (int i = 0; i < 10; i++) tick(20);
    tick(3000); CHECK(pan.restarted && fabsf(pan.vel) <= MAX_ACCEL_DPS2 * 0.02f + 0.01f, "3 s hold-up not treated as a restart (vel %.1f)", pan.vel); }
  // I. a gesture started at any uptime, including after 24.9 days, starts and finishes
  for (uint32_t up : {1000u, 0x7FFFF000u, 0x80000000u + 1000u, 0xC0000000u, 0xFFFFF000u}) {
    reset(); nowMs = up; startGesture(G_YES, 5); int i = 0; for (; i < 1000 && gSteps; i++) tick(20);
    CHECK(!gSteps, "gesture started at uptime %u ms never finished", up);
  }
  // J. jittery loops (alternating 20/100 ms, random 20..120 ms) still finish a full turn in reasonable time
  for (int mode = 0; mode < 2; mode++) {
    reset(); nowMs = 1000; for (int i = 0; i < 20; i++) tick(20);
    setTarget(pan, 60); setTarget(nod, 30); uint32_t t0 = nowMs; int i = 0;
    for (; i < 3000 && !(pan.pos == 60 && nod.pos == nod.target && pan.vel == 0 && nod.vel == 0); i++) { tick(mode == 0 ? (i & 1 ? 100 : 20) : 20 + rnd() % 101); audit("jitter"); }
    float secs = (nowMs - t0) / 1000.0f;
    CHECK(secs < 3.0f, "jittery loop %d: a 60 degree turn took %.1f s", mode, secs);
    printf("   jittery loop %s: 60 degree turn in %.2f s\n", mode ? "20..120 ms" : "20/100 ms", secs);
  }
  // K. biggest single pulse change (degrees) during a full 120-degree turn, by loop period, and after one gap in a 20 ms loop
  printf("K biggest pulse jump in one step during a 120 degree turn:");
  for (int per : {20, 30, 40, 60, 80, 100, 150, 260}) {
    reset(); nowMs = 1000; for (int i = 0; i < 30; i++) tick(per); pan.pos = pan.target = -60; writes.clear(); lastDeg[0] = NAN; worstJump = 0;
    setTarget(pan, 60); for (int i = 0; i < 3000 && !(pan.pos == 60 && pan.vel == 0); i++) { tick(per); audit("K"); }
    printf(" %d ms %.1f |", per, worstJump);
  }
  for (int g : {70, 150, 240, 600}) {
    reset(); nowMs = 1000; for (int i = 0; i < 30; i++) tick(20); pan.pos = pan.target = -60; writes.clear(); lastDeg[0] = NAN; worstJump = 0;
    setTarget(pan, 60); for (int i = 0; i < 25; i++) { tick(20); audit("K"); } tick(g); audit("K"); for (int i = 0; i < 300; i++) { tick(20); audit("K"); }
    printf(" gap %d ms %.1f |", g, worstJump);
  }
  printf("\n");
  printf("E retarget at speed: %d runs; F largest trim: 4 runs; G reversing: 13 runs; worst acceleration in any step %.0f deg/s2\n", eRuns, worstStepAcc);
  printf("%ld checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
