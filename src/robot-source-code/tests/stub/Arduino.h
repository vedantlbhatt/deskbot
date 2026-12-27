// Minimal stand-ins so addons.h compiles on a computer for testing.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <algorithm>
#include <map>
#include <vector>
using std::max; using std::min;
#define DEG_TO_RAD 0.017453292519943295f
template <class T, class A, class B> T constrain(T v, A lo, B hi) { return v < (T)lo ? (T)lo : v > (T)hi ? (T)hi : v; }
struct String : std::string { String() {} String(const char *s) : std::string(s) {} String(int v) : std::string(std::to_string(v)) {} };
extern uint32_t fakeMillis; inline uint32_t millis() { return fakeMillis; } inline void delay(int ms) { fakeMillis += ms; }
// PWM stand-ins: remember what was asked of each channel
extern std::map<int, uint32_t> fakeLedc; extern std::map<int, int> fakeLedcPin;
inline void ledcSetup(int, int, int) {} inline void ledcAttachPin(int pin, int ch) { fakeLedcPin[ch] = pin; } inline void ledcWrite(int ch, uint32_t d) { fakeLedc[ch] = d; }
