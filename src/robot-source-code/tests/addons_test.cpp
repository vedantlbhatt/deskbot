// Host test of the add-on logic: wheel mixing for each base, edge-of-desk blocking, phone-let-go timeout, arm pulses.
//   g++ -std=c++17 -Istub -I../src -DADDON_ARMS=1 -DADDON_GLOW=1 -DADDON_DRIVE=<1|2|3> addons_test.cpp
#include "addons.h"
#include <cassert>
#include <cstdio>
uint32_t fakeMillis = 1000; FakeWire Wire; std::map<int, uint32_t> fakeLedc; std::map<int, int> fakeLedcPin;
using namespace addons;
static void go(float x, float f, float w) { driveCommand(x, f, w); driveLoop(); }
static int M(int i) { return i < 2 ? mc1.speed[i + 1] : mc2.speed[i - 1]; }
int main() {
  Wire.present[16] = Wire.present[17] = Wire.present[EDGE_ADDR] = Wire.present[ARMS_ADDR] = true;
  driveSetup(); assert(driveOk && edgeOk && mc1.timeout == 500);
  const int P = DRIVE_MAX_POWER;
#if ADDON_DRIVE == 1
  go(0, 1, 0); assert(M(0) == P && M(1) == P);                 // forward: both sides forward
  go(0, 0, 1); assert(M(0) == P && M(1) == -P);                // spin clockwise: left forward, right back
  go(1, 0, 0); assert(M(0) == 0 && M(1) == 0);                 // cannot slide sideways
  Wire.edge[0] = 250;                                          // front-left sensor hangs over the edge
  go(0, 1, 0); assert(M(0) < P / 2 && M(1) < P / 2);           // forward is cut
  go(0, -1, 0); assert(M(0) == -P && M(1) == -P);              // backing away still works
  go(0, 0, 1); assert(M(0) == 0 && M(1) == 0);                 // no turning while a corner is over the edge
#elif ADDON_DRIVE == 2
  go(0, 1, 0); for (int i = 0; i < 4; i++) assert(M(i) == P);
  go(1, 0, 0); assert(M(0) == P && M(1) == -P && M(2) == -P && M(3) == P);     // slide right: diagonal pairs oppose
  go(0, 0, 1); assert(M(0) == P && M(1) == -P && M(2) == P && M(3) == -P);
  go(1, 1, 0); assert(M(0) == P && M(1) == 0 && M(2) == 0 && M(3) == P);       // diagonal: one pair only
  Wire.edge[2] = 250; Wire.edge[3] = 250;                      // both right-hand sensors over the edge
  go(1, 0, 0); for (int i = 0; i < 4; i++) assert(abs(M(i)) <= 4);         // sliding right is blocked
  go(-1, 0, 0); assert(M(0) == -P && M(3) == -P);              // sliding left still works
#else
  go(0, 1, 0); assert(M(0) == 0 && M(1) < 0 && M(2) > 0 && M(1) == -M(2));     // forward: front wheel idle, rear pair oppose
  go(1, 0, 0); assert(M(0) == P && M(1) == -P / 2 && M(2) == -P / 2);          // slide right: front wheel does most
  go(0, 0, 1); assert(M(0) == P && M(1) == P && M(2) == P);                    // spin: all the same way
  int s = 0; go(0.3f, 0.7f, 0); for (int i = 0; i < 3; i++) s += M(i); assert(abs(s) <= 2);   // pure translation has no net spin
  Wire.edge[4] = 250;                                          // a sensor looking forward-right
  go(0, 1, 0); float before = 0; (void)before; assert(edgeMask == 1 << 4);
  go(0, -1, 0); assert(M(1) > 0 && M(2) < 0);                  // backing away works
#endif
  Wire.edge.clear(); go(0, 1, 0); fakeMillis += 500; driveLoop(); for (int i = 0; i < 4; i++) assert(M(i) == 0);   // phone let go
  Wire.present[EDGE_ADDR] = false; driveSetup(); go(0, 1, 0);                  // edge sensors unplugged: refuses to travel
#if ADDON_DRIVE == 3
  assert(M(0) == 0 && M(1) == 0 && M(2) == 0);
#else
  assert(M(0) == 0 && M(1) == 0);
#endif
  // arms: pulses stay inside the servo's range, arms mirror each other, and they relax when hanging
  armsSetup(); assert(armsOk);
  assert(abs(armUs(0, 0) + armUs(1, 0) - 3000) <= 1 && armUs(1, -170) >= 550 && armUs(1, 0) <= 2450 && armUs(1, -85) == 1500);
  assert(armsPlay("wave") && !armsPlay("nonsense"));
  for (int i = 0; i < 400; i++) { fakeMillis += 20; armsLoop(0.02f); assert(arm[1].pos <= 0.01f && arm[1].pos >= -170.01f); }
  assert(arm[1].pos == 0 && !arm[1].driving && !aSteps);
#if BOARD == 1
  // arms straight on two pins: right pins, duty always a legal servo pulse (0.55-2.45 ms of 20 ms at 14 bit) and zero once relaxed
  assert(fakeLedcPin[2] == ARM_PIN_L && fakeLedcPin[3] == ARM_PIN_R && fakeLedc[2] == 0 && fakeLedc[3] == 0);
  armsPlay("cheer"); for (int i = 0; i < 40; i++) { fakeMillis += 20; armsLoop(0.02f); for (int c = 2; c < 4; c++) assert(fakeLedc[c] >= 450 && fakeLedc[c] <= 2007); }
  for (int i = 0; i < 400; i++) { fakeMillis += 20; armsLoop(0.02f); } assert(fakeLedc[2] == 0 && fakeLedc[3] == 0);
#endif
  glowSetup(0x102030); glowPulse(0xFF0000, 1000); glowLoop(); assert(ring.px[0][0] > 0 && ring.px[0][2] == 0 && ring.br == GLOW_MAX_BRIGHTNESS);
  printf("addons (drive kind %d): all tests passed\n", ADDON_DRIVE);
}
