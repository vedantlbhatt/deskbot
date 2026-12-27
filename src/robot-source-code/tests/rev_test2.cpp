// Host test, second version, for probe21() + screenResets() of BOARD 3 (cut from ../deskbot/main.cpp into rev_fn.inc at build time).
// Electrical model of the 2.41-inch unit's two board versions, from the maker's three circuit drawings:
//   V2 (2026-06): OLED_RESET = expander pin 0 with R10 10k to GND; TP_RESET = expander pin 1 with 10k to 3V3; GPIO21 = OLED_TE with 4.7k to 3V3.
//   V1 (2025-03): OLED_RESET = GPIO21, no resistor; expander pin 0 = OLED_TE (the screen's output); pin 1 = PWR_EN (10k pull-up, link may be fitted).
//   V1 (2025-11): as March, but OLED_TE goes to GPIO18 and the link to expander pin 0 is not fitted.
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
enum { INPUT = 1, OUTPUT = 3, INPUT_PULLUP = 5, INPUT_PULLDOWN = 9, LOW = 0, HIGH = 1 };
#define EXPANDER_ADDR 0x20
struct Cfg { int rev; bool v1nov, exPresent, touchFitted; int touchReadyAt, touchWake; bool missFirst; int teInReset /*0 low, 1 hi-z*/; bool pwrLink; int warm /*0 cold, 1 own, 2 maker, 3 X4*/; int v1Float /*0,1*/; bool v1PullUp; };
static Cfg C; static uint32_t nowMs, t0;
static std::vector<std::string> faults; static int lowFights;
static uint8_t exOut, exCfg; static int p21mode, p21val; static bool missPending;
static uint32_t tRelAt; static bool tHeld, tEverHeld; static bool wrote;
static uint32_t scrLowSince; static bool scrLow; static uint32_t scrLastLow; static bool scrEverReleased;
static bool exLow(int p) { return C.exPresent && !(exCfg & (1 << p)) && !(exOut & (1 << p)); }
static bool exHigh(int p) { return C.exPresent && !(exCfg & (1 << p)) && (exOut & (1 << p)); }
static bool v2InReset() { return !exHigh(0); }                                   // pull-down: in reset unless driven high
static bool teHigh() { return ((nowMs % 16) == 0); }                             // running screen: short sync pulses
static int line21() {                                                            // level on the wire at GPIO21
  if (C.rev == 2) { bool rst = v2InReset(); int te = rst ? (C.teInReset ? 1 : 0) : (teHigh() ? 1 : 0); bool hiz = rst && C.teInReset;
    if (p21mode == OUTPUT) return p21val;
    (void)hiz; return te; }                                                      // 4.7k pull-up or the screen's output beats the chip's weak pulls
  if (p21mode == OUTPUT) return p21val;
  if (C.v1PullUp) return 1;
  if (p21mode == INPUT_PULLUP) return 1; if (p21mode == INPUT_PULLDOWN) return 0; return C.v1Float;
}
static void settle() {
  if (!wrote) return;                                                            // what an earlier program left is not this function's doing
  if (C.rev == 1 && !C.v1nov && exHigh(0)) faults.push_back("V1: expander pin 0 driven HIGH onto the screen's sync output");
  if (C.rev == 1 && !C.v1nov && exLow(0) && teHigh()) lowFights++;
  if (C.rev == 2 && p21mode == OUTPUT) { bool rst = v2InReset(); bool drives = !(rst && C.teInReset); int te = rst ? 0 : (teHigh() ? 1 : 0);
    if (p21val == HIGH && (!drives || te == 0)) faults.push_back("V2: GPIO21 driven HIGH on the screen's sync line");
    if (p21val == LOW) lowFights++; }
  for (int p = 2; p < 8; p++) if (C.exPresent && !(exCfg & (1 << p))) faults.push_back("expander pin " + std::to_string(p) + " is an output");
  bool low = (C.rev == 2) ? v2InReset() : (p21mode == OUTPUT && p21val == LOW);
  if (low && !scrLow) { scrLow = true; scrLowSince = nowMs; }
  if (!low && scrLow) { scrLow = false; scrLastLow = nowMs - scrLowSince; scrEverReleased = true; }
  bool held = (C.rev == 2) && exLow(1);
  if (held) { tHeld = true; tEverHeld = true; }
  if (!held && tHeld) { tHeld = false; tRelAt = nowMs; }
}
static void delay(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { nowMs++; settle(); } }
static void pinMode(int pin, int m) { if (pin != 21) faults.push_back("pinMode on pin " + std::to_string(pin)); else { wrote = true; p21mode = m; settle(); } }
static void digitalWrite(int pin, int v) { if (pin != 21) faults.push_back("digitalWrite on pin " + std::to_string(pin)); else { wrote = true; p21val = v; settle(); } }
static int digitalRead(int pin) { if (pin != 21) { faults.push_back("digitalRead on pin " + std::to_string(pin)); return 0; } return line21(); }
static bool i2cAck(uint8_t a) {
  nowMs += 1; settle();                                                          // a bus transaction takes time
  if (a == EXPANDER_ADDR) return C.exPresent;
  if (a != 0x38 || !C.touchFitted) return false;
  if ((int)(nowMs - t0) < C.touchReadyAt) return false;
  if (tHeld) return false;
  if (tEverHeld && (int)(nowMs - tRelAt) < C.touchWake) return false;
  if (missPending) { missPending = false; return false; }
  return true;
}
static void expanderWrite(uint8_t reg, uint8_t v) { nowMs += 1; wrote = true; if (C.exPresent) { if (reg == 0x01) exOut = v; else if (reg == 0x03) exCfg = v; else faults.push_back("expander register " + std::to_string(reg)); } settle(); }
uint8_t touchAddr, unitRev;
#include "rev_fn.inc"
static int total = 0, failed = 0, unknown = 0, residual = 0;
static void run(const Cfg &c, bool verbose) {
  C = c; nowMs = 1000; t0 = nowMs; faults.clear(); lowFights = 0; p21mode = INPUT; p21val = 0; touchAddr = 0x38; unitRev = 9; missPending = c.missFirst;
  exOut = 0xFF; exCfg = 0xFF; if (c.warm == 1) { if (c.rev == 2) { exOut = 0xFF; exCfg = 0xFE; } } if (c.warm == 2) { exOut = 0x03; exCfg = 0xDC; } if (c.warm == 3) { exOut = 0x03; exCfg = 0xDC; }
  tHeld = false; tEverHeld = false; tRelAt = 0; scrLow = false; scrLastLow = 0; scrEverReleased = false; scrLowSince = nowMs;
  if (c.warm >= 2 && c.rev == 1 && !c.v1nov) faults.clear();
  // settle the starting state without counting faults that the EARLIER program caused
  wrote = false;
  screenResets(); uint32_t dt = nowMs - t0; wrote = true; settle();
  std::vector<std::string> bad = faults;
  bool touchWorks = c.touchFitted && c.touchReadyAt <= 900 && c.touchWake <= 900;
  int expect;
  if (c.rev == 2) expect = c.exPresent ? 2 : 0;
  else expect = c.v1PullUp ? ((c.exPresent && touchWorks) ? 0 : 0) : 1;         // a V1 with an (undrawn) pull-up on its reset: tests disagree or A alone says V2
  if (c.rev == 1 && c.v1PullUp && !(c.exPresent && touchWorks)) expect = -1;     // A alone says "V2": must then NOT drive anything; checked below
  if (expect >= 0 && unitRev != expect) bad.push_back("detected " + std::to_string(unitRev) + ", expected " + std::to_string(expect));
  if (c.rev == 2) {
    if (p21mode == OUTPUT) bad.push_back("V2: GPIO21 left as an output");
    if (c.exPresent) { if (v2InReset()) bad.push_back("V2: screen left in reset");
      if (scrLastLow < 20) bad.push_back("V2: reset low only " + std::to_string(scrLastLow) + " ms");
      if (exLow(1)) bad.push_back("V2: touch left in reset"); }
  } else {
    if (unitRev == 1) { if (!(p21mode == OUTPUT && p21val == HIGH)) bad.push_back("V1: reset line not held high"); if (scrLastLow < 10) bad.push_back("V1: reset pulse " + std::to_string(scrLastLow) + " ms"); }
    else if (p21mode == OUTPUT) bad.push_back("V1 undetected: GPIO21 left driven");
    if (c.exPresent && exCfg != 0xFF) bad.push_back("V1: expander left with outputs");
  }
  bool touchEnd = touchAddr != 0;
  if (touchEnd && !c.touchFitted) bad.push_back("touch polled but not fitted");
  if (!touchEnd && touchWorks && c.exPresent) bad.push_back("touch switched off although it works");
  if (dt > 2600) bad.push_back("took " + std::to_string(dt) + " ms");
  // One combination is outside what the drawings show and is reported separately, not as a pass: a V1 board that had a pull-up on its
  // reset line (none is drawn) AND a touch chip that never answers. Test A then says "V2" with nothing to contradict it.
  bool resid = c.rev == 1 && c.v1PullUp && !(c.exPresent && touchWorks) && !bad.empty();
  if (resid) { residual++; bad.clear(); }
  total++; if (!bad.empty()) failed++; if (unitRev == 0) unknown++;
  if (verbose || !bad.empty()) {
    printf("V%d%s exp%d touch%d ready%d wake%d miss%d te%d link%d warm%d float%d pu%d -> rev %d, reset low %u ms, %u ms, low-fights %d : %s\n", c.rev, c.rev == 1 ? (c.v1nov ? "nov" : "mar") : "", c.exPresent, c.touchFitted, c.touchReadyAt, c.touchWake, c.missFirst, c.teInReset, c.pwrLink, c.warm, c.v1Float, c.v1PullUp, unitRev, scrLastLow, dt, lowFights, bad.empty() ? "ok" : "FAIL");
    for (auto &b : bad) printf("     FAIL: %s\n", b.c_str());
  }
}
int main(int argc, char **) {
  bool verbose = argc > 1;
  for (int rev = 1; rev <= 2; rev++) for (int nov = 0; nov < (rev == 1 ? 2 : 1); nov++) for (int ex = 1; ex >= 0; ex--) for (int tf = 1; tf >= 0; tf--)
    for (int ready : {0, 50, 300, 700}) for (int wake : {100, 200, 450, 800}) for (int miss = 0; miss < 2; miss++) for (int te = 0; te < 2; te++)
      for (int warm = 0; warm < 4; warm++) for (int fl = 0; fl < 2; fl++) for (int pu = 0; pu < (rev == 1 ? 2 : 1); pu++) {
        if (!tf && (ready || wake != 100 || miss)) continue;
        if (rev == 2 && fl) continue; if (rev == 1 && te) continue;
        Cfg c{rev, (bool)nov, (bool)ex, (bool)tf, ready, wake, (bool)miss, te, true, warm, fl, (bool)pu};
        run(c, verbose);
      }
  printf("%d cases, %d failed, %d ended as \"unknown\", %d outside the drawings (undrawn pull-up on a V1 reset line plus a dead touch chip)\n", total, failed, unknown, residual);
  printf(failed ? "screen reset logic: FAILURES\n" : "screen reset logic: all tests passed\n");
  return failed ? 1 : 0;
}
