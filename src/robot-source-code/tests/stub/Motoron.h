#pragma once
#include "Arduino.h"
struct MotoronI2C { int addr; int16_t speed[4] = {0, 0, 0, 0}; int timeout = 0; MotoronI2C(int a) : addr(a) {}
  void reinitialize() {} void disableCrc() {} void clearResetFlag() {} void setCommandTimeoutMilliseconds(int ms) { timeout = ms; }
  void setMaxAcceleration(int, int) {} void setMaxDeceleration(int, int) {} void setSpeed(int m, int16_t s) { speed[m] = s; } };
