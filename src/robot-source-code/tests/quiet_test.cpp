// Host test for the quiet-hours rule; the function text is lifted from main.cpp by the build line.
#include <cassert>
#include <cstdio>
#include "quiet_fn.inc"
int main() {
  assert(!quietAt(600, -1, -1) && !quietAt(-1, 0, 60) && !quietAt(600, 300, 300));
  assert(quietAt(600, 540, 660) && !quietAt(539, 540, 660) && quietAt(540, 540, 660) && !quietAt(660, 540, 660));
  // 22:30 -> 07:15 across midnight
  assert(quietAt(1350, 1350, 435) && quietAt(1439, 1350, 435) && quietAt(0, 1350, 435) && quietAt(434, 1350, 435) && !quietAt(435, 1350, 435) && !quietAt(720, 1350, 435) && !quietAt(1349, 1350, 435));
  int n = 0; for (int m = 0; m < 1440; m++) n += quietAt(m, 1350, 435); assert(n == 90 + 435);
  puts("quiet hours: all tests passed");
}
