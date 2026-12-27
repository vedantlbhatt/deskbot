#pragma once
#include "Arduino.h"
#define NEO_GRB 0
#define NEO_KHZ800 0
struct Adafruit_NeoPixel { uint8_t px[64][3]; int br = 255; Adafruit_NeoPixel(int, int, int) {} void begin() {} void show() {} void setBrightness(int b) { br = b; }
  void setPixelColor(int i, uint8_t r, uint8_t g, uint8_t b) { px[i][0] = r; px[i][1] = g; px[i][2] = b; } };
