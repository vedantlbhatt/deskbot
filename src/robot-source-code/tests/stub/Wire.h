#pragma once
#include "Arduino.h"
struct FakeWire {
  std::map<int, bool> present; std::map<int, uint8_t> edge; uint8_t addr = 0, cmd = 0; std::vector<std::vector<uint8_t>> log; std::vector<uint8_t> cur;
  void begin(int, int, int) {} void beginTransmission(uint8_t a) { addr = a; cur = {a}; }
  void write(uint8_t b) { cur.push_back(b); cmd = b; } int endTransmission() { log.push_back(cur); return present[addr] ? 0 : 2; }
  int requestFrom(int, int) { return 1; } int available() { return 1; }
  int read() { int sel = (cmd >> 4) & 7, ch = ((sel & 3) << 1) | (sel >> 2); return edge.count(ch) ? edge[ch] : 20; }
};
extern FakeWire Wire;
