#pragma once
// Optional hardware: arms, base light ring, driving base. Switch each on in config.h.
// Everything here talks over the board's I2C pads (SDA 11, SCL 10) except the light ring (one data pin).
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#if ADDON_GLOW
#include <Adafruit_NeoPixel.h>
#endif
#if ADDON_DRIVE
#include <Motoron.h>
#endif
#if ADDON_VOICE
#include <driver/i2s.h>
#endif

namespace addons {
bool wireUp = false;
inline void wireBegin() { if (!wireUp) { Wire.begin(I2C_SDA, I2C_SCL, 400000); wireUp = true; } }
inline bool i2cPresent(uint8_t addr) { Wire.beginTransmission(addr); return Wire.endTransmission() == 0; }

// ------------------------------------------------------------------ arms
// Two SG51R servos: on Monty straight on two pads of the XIAO, on the cube robot on a PCA9685 servo driver
// (channel 0 = left arm, 1 = right arm).
// Arm angle: 0 = hanging down, -90 = pointing forward, -170 = almost straight up.
#if ADDON_ARMS
struct Arm { float pos, target; bool driving; uint32_t arrivedAt; };
Arm arm[2] = {{0, 0, false, 0}, {0, 0, false, 0}};
bool armsOk = false;
struct ArmStep { int16_t l, r; uint16_t ms; };
const ArmStep A_REST[]  = {{0, 0, 0}};
const ArmStep A_WAVE[]  = {{0, -160, 450}, {0, -120, 250}, {0, -160, 250}, {0, -120, 250}, {0, -160, 250}, {0, 0, 0}};
const ArmStep A_HUG[]   = {{-70, -70, 600}, {-95, -95, 900}, {0, 0, 0}};
const ArmStep A_CHEER[] = {{-165, -165, 500}, {-140, -140, 250}, {-165, -165, 250}, {-140, -140, 250}, {0, 0, 0}};
const ArmStep *aSteps = nullptr; int aCount = 0, aIndex = 0; uint32_t aNextAt = 0;
#if BOARD != 0
void pcaPulse(uint8_t ch, int us) {            // direct: PWM channels 2 and 3 (their own timer, 50 Hz). us = 0 = no pulses, servo relaxes
  ledcWrite(2 + ch, us <= 0 ? 0 : (uint32_t)((uint64_t)us * 16383 / 20000u));
}
#else
void pcaWrite(uint8_t reg, uint8_t val) { Wire.beginTransmission(ARMS_ADDR); Wire.write(reg); Wire.write(val); Wire.endTransmission(); }
void pcaPulse(uint8_t ch, int us) {            // us = 0 switches the channel fully off (servo relaxes)
  uint16_t off = us <= 0 ? 0 : (uint16_t)((uint32_t)us * 4096 / 20000);
  Wire.beginTransmission(ARMS_ADDR); Wire.write(0x06 + 4 * ch);
  Wire.write(0); Wire.write(0); Wire.write(off & 0xFF); Wire.write(us <= 0 ? 0x10 : (off >> 8)); Wire.endTransmission();
}
#endif
int armUs(int i, float deg) {                  // -85 deg (arm forward-ish) sits at the servo's centre
  float d = (deg + 85.0f) * (i == 0 ? -1.0f : 1.0f) * (ARMS_INVERT ? -1.0f : 1.0f);
  return constrain((int)(1500 + d * (2000.0f / 180.0f)), 550, 2450);
}
void armsSetup() {
#if BOARD != 0
  ledcSetup(2, 50, 14); ledcAttachPin(ARM_PIN_L, 2); ledcSetup(3, 50, 14); ledcAttachPin(ARM_PIN_R, 3);
  armsOk = true;                               // nothing to ask: a servo on a bare pin cannot answer
#else
  wireBegin(); armsOk = i2cPresent(ARMS_ADDR); if (!armsOk) return;
  pcaWrite(0x00, 0x10); pcaWrite(0xFE, 121); pcaWrite(0x00, 0x20); delay(2);   // sleep, 50 Hz, wake with auto-increment
#endif
  for (int i = 0; i < 2; i++) { pcaPulse(i, armUs(i, 0)); arm[i].driving = true; delay(250); }
}
bool armsPlay(const String &g) {
  if (!armsOk) return false;
  if (g == "wave") { aSteps = A_WAVE; aCount = 6; } else if (g == "hug") { aSteps = A_HUG; aCount = 3; }
  else if (g == "cheer") { aSteps = A_CHEER; aCount = 5; } else if (g == "rest") { aSteps = A_REST; aCount = 1; } else return false;
  aIndex = 0; aNextAt = 0; return true;
}
void armsLoop(float dt) {
  if (!armsOk) return;
  uint32_t now = millis();
  if (aSteps && now >= aNextAt) {
    if (aIndex >= aCount) aSteps = nullptr;
    else { const ArmStep &s = aSteps[aIndex++]; arm[0].target = s.l; arm[1].target = s.r; aNextAt = now + s.ms; }
  }
  for (int i = 0; i < 2; i++) {
    Arm &a = arm[i]; float e = a.target - a.pos, st = 240.0f * dt;
    if (fabsf(e) < 0.1f) {
      if (a.driving && a.arrivedAt == 0) a.arrivedAt = now;
      if (a.driving && a.target > -5 && now - a.arrivedAt > 1200) { pcaPulse(i, 0); a.driving = false; }   // relax only when hanging down
      continue;
    }
    a.pos = fabsf(e) <= st ? a.target : a.pos + (e > 0 ? st : -st); a.arrivedAt = 0; a.driving = true;
    pcaPulse(i, armUs(i, a.pos));
  }
}
#else
inline void armsSetup() {} inline void armsLoop(float) {} inline bool armsPlay(const String &) { return false; }
const bool armsOk = false;
#endif

// ------------------------------------------------------------------ glow
#if ADDON_GLOW
Adafruit_NeoPixel ring(GLOW_PIXELS, GLOW_PIN, NEO_GRB + NEO_KHZ800);
uint32_t glowColor = 0xFF9040, glowPulseAt = 0, glowPulseMs = 0, glowPulseColor = 0;
void glowSetup(uint32_t saved) { glowColor = saved; ring.begin(); ring.setBrightness(GLOW_MAX_BRIGHTNESS); ring.show(); }
void glowPulse(uint32_t rgb, uint32_t ms) { glowPulseColor = rgb; glowPulseAt = millis(); glowPulseMs = ms; }
void glowLoop() {                               // call ~25 times a second
  uint32_t now = millis(); bool pulsing = now - glowPulseAt < glowPulseMs;   // elapsed time: safe across the 49.7-day wrap
  uint32_t c = pulsing ? glowPulseColor : glowColor;
  float k = pulsing ? 0.35f + 0.65f * (0.5f + 0.5f * sinf(now / 120.0f)) : 0.75f + 0.25f * sinf(now / 1600.0f);   // heartbeat, or slow breathing
  uint8_t r = ((c >> 16) & 255) * k, g = ((c >> 8) & 255) * k, b = (c & 255) * k;
  for (int i = 0; i < GLOW_PIXELS; i++) ring.setPixelColor(i, r, g, b);
  ring.show();
}
#else
inline void glowSetup(uint32_t) {} inline void glowLoop() {} inline void glowPulse(uint32_t, uint32_t) {}
uint32_t glowColor = 0;
#endif

// ----------------------------------------------------------------- voice
// MAX98357A I2S amplifier and a small speaker: soft sine chimes instead of the buzzer's square wave.
#if ADDON_VOICE
bool voiceOk = false;
void voiceSetup() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX); cfg.sample_rate = 16000; cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT; cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = 4; cfg.dma_buf_len = 256; cfg.tx_desc_auto_clear = true;
  if (VOICE_MCLK >= 0) { cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256; cfg.fixed_mclk = 0; }
  i2s_pin_config_t pins = {}; pins.mck_io_num = VOICE_MCLK >= 0 ? VOICE_MCLK : I2S_PIN_NO_CHANGE; pins.bck_io_num = VOICE_BCLK; pins.ws_io_num = VOICE_LRC; pins.data_out_num = VOICE_DIN; pins.data_in_num = I2S_PIN_NO_CHANGE;
  voiceOk = i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) == ESP_OK && i2s_set_pin(I2S_NUM_0, &pins) == ESP_OK;
#if VOICE_CODEC
  // ES8311 sound chip at address 0x18, set up for a 4.096 MHz clock on its MCLK pin, 16 kHz, 16 bits, playback.
  // Register values follow Espressif's es8311 driver (Apache-2.0) for that clock and rate.
  static const uint8_t init[][2] = {{0x00, 0x1F}, {0x00, 0x00}, {0x00, 0x80}, {0x01, 0x3F}, {0x06, 0x03}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00},
                                    {0x07, 0x00}, {0x08, 0xFF}, {0x09, 0x0C}, {0x0A, 0x0C}, {0x0D, 0x01}, {0x0E, 0x02}, {0x12, 0x00}, {0x13, 0x10}, {0x1C, 0x6A}, {0x37, 0x08},
                                    {0x32, 200}};
  wireBegin();
  if (!i2cPresent(0x18)) voiceOk = false;
  for (auto &r : init) { Wire.beginTransmission(0x18); Wire.write(r[0]); Wire.write(r[1]); if (Wire.endTransmission() != 0) voiceOk = false; }
  if (VOICE_PA >= 0) { pinMode(VOICE_PA, OUTPUT); digitalWrite(VOICE_PA, voiceOk ? HIGH : LOW); }
#endif
}
// one note: sine with a short fade in and a long fade out so it rings like a bell rather than beeps
size_t voiceFill(int16_t *buf, size_t cap, int hz, int ms) {
  size_t n = (size_t)16000 * ms / 1000; if (n > cap) n = cap;
  for (size_t i = 0; i < n; i++) {
    float env = i < 80 ? i / 80.0f : 1.0f - (float)(i - 80) / (float)(n - 80);
    buf[i] = (int16_t)(sinf(6.2831853f * hz * i / 16000.0f) * env * env * 32000.0f * VOICE_VOLUME);
  }
  return n;
}
void voiceChime(int a, int b, int c) {
  if (!voiceOk) return;
  static int16_t buf[16000 * 220 / 1000]; int f[3] = {a, b, c};
  for (int k = 0; k < 3; k++) { size_t n = voiceFill(buf, sizeof buf / 2, f[k], k == 2 ? 220 : 130), done; i2s_write(I2S_NUM_0, buf, n * 2, &done, portMAX_DELAY); }
  memset(buf, 0, 512); size_t done; for (int k = 0; k < 8; k++) i2s_write(I2S_NUM_0, buf, 512, &done, portMAX_DELAY);    // flush with silence
}
#else
inline void voiceSetup() {} inline void voiceChime(int, int, int) {}
const bool voiceOk = false;
#endif

// ----------------------------------------------------------------- drive
// DRIVE kinds: 1 = two motors (Scoot, Tank), 2 = four mecanum wheels (Crab), 3 = three omni wheels (Orbit).
// Commands are x (right), f (forward), w (spin, + = clockwise seen from above), each -1..1.
#if ADDON_DRIVE
MotoronI2C mc1(16), mc2(17);
bool driveOk = false, edgeOk = false;
float cmdX = 0, cmdF = 0, cmdW = 0; uint32_t cmdAt = 0; uint8_t edgeMask = 0;
#if ADDON_DRIVE == 3
const int N_EDGE = 6;       // direction each edge sensor looks in, as (right, forward)
const float EDGE_DIR[N_EDGE][2] = {{0.37f, -0.93f}, {-0.37f, -0.93f}, {-0.99f, 0.14f}, {-0.62f, 0.79f}, {0.62f, 0.79f}, {0.99f, 0.14f}};
#else
const int N_EDGE = 4;       // front-left, rear-left, front-right, rear-right
const float EDGE_DIR[N_EDGE][2] = {{-0.5f, 0.87f}, {-0.5f, -0.87f}, {0.5f, 0.87f}, {0.5f, -0.87f}};
#endif
void mcInit(MotoronI2C &m, int motors) {
  m.reinitialize(); m.disableCrc(); m.clearResetFlag();
  m.setCommandTimeoutMilliseconds(500);         // the driver stops the wheels by itself if the robot's brain hangs
  for (int i = 1; i <= motors; i++) { m.setMaxAcceleration(i, 140); m.setMaxDeceleration(i, 300); }
}
void driveSetup() {
  wireBegin(); driveOk = i2cPresent(16) && (ADDON_DRIVE == 1 || i2cPresent(17)); edgeOk = i2cPresent(EDGE_ADDR);
  if (!driveOk) return;
  mcInit(mc1, 2); if (ADDON_DRIVE != 1) mcInit(mc2, 2);
}
uint8_t edgeRead(int ch) {                      // ADS7830, single-ended channel ch, 8-bit
  Wire.beginTransmission(EDGE_ADDR); Wire.write(0x84 | (((ch >> 1) | ((ch & 1) << 2)) << 4)); Wire.endTransmission();
  Wire.requestFrom((int)EDGE_ADDR, 1); return Wire.available() ? Wire.read() : 255;
}
void driveCommand(float x, float f, float w) { if (!(x > -2 && x < 2)) x = 0; if (!(f > -2 && f < 2)) f = 0; if (!(w > -2 && w < 2)) w = 0;   // "nan", "inf" or nonsense from the page: stop
  cmdX = constrain(x, -1, 1); cmdF = constrain(f, -1, 1); cmdW = constrain(w, -1, 1); cmdAt = millis(); }
void setMotor(int idx, float v) {               // idx 0..3 -> driver 1 motors 1,2 then driver 2 motors 1,2
  if ((DRIVE_INVERT >> idx) & 1) v = -v;
  int16_t s = (int16_t)(constrain(v, -1, 1) * DRIVE_MAX_POWER);
  if (idx < 2) mc1.setSpeed(idx + 1, s); else mc2.setSpeed(idx - 1, s);
}
bool driveLoop() {                              // call 20 times a second. Returns true when an edge just stopped a move.
  if (!driveOk) return false;
  float x = cmdX, f = cmdF, w = cmdW;
  if (millis() - cmdAt > 400) x = f = w = 0;    // phone let go, or the connection dropped
  if (ADDON_DRIVE == 1) x = 0;
  bool blocked = false; edgeMask = 0;
  if (!edgeOk && DRIVE_NEEDS_EDGE_SENSORS) x = f = 0;          // no edge sensors answering: only spinning on the spot is allowed
  if (edgeOk) {
    for (int i = 0; i < N_EDGE; i++) if (edgeRead(i) >= EDGE_THRESHOLD) edgeMask |= 1 << i;   // no desk under this sensor
    for (int pass = 0; pass < 6; pass++)                       // several passes: removing one direction can re-add a little of another
      for (int i = 0; i < N_EDGE; i++) if (edgeMask & (1 << i)) {
        float dot = x * EDGE_DIR[i][0] + f * EDGE_DIR[i][1];
        if (dot > 0) { x -= dot * EDGE_DIR[i][0]; f -= dot * EDGE_DIR[i][1]; blocked = true; }
      }
    for (int i = 0; i < N_EDGE; i++)                           // anything still heading for a tripped sensor: stop
      if ((edgeMask & (1 << i)) && x * EDGE_DIR[i][0] + f * EDGE_DIR[i][1] > 0.02f) x = f = 0;
  }
  if (edgeMask && ADDON_DRIVE == 1) w = 0;                     // a tracked or two-wheel base swings its corners out when it turns
  float m[4] = {0, 0, 0, 0}; int n = 2;
#if ADDON_DRIVE == 1
  m[0] = f + w; m[1] = f - w;                                  // left, right
#elif ADDON_DRIVE == 2
  n = 4; m[0] = f + x + w; m[1] = f - x - w; m[2] = f - x + w; m[3] = f + x - w;   // front-left, front-right, rear-left, rear-right
#else
  n = 3; const float A[3] = {270, 30, 150};                    // wheel positions, degrees from the robot's right, front wheel first
  for (int i = 0; i < 3; i++) { float a = A[i] * DEG_TO_RAD; m[i] = -sinf(a) * x - cosf(a) * f + w; }
#endif
  float big = 1; for (int i = 0; i < n; i++) big = max(big, fabsf(m[i]));
  for (int i = 0; i < n; i++) setMotor(i, m[i] / big);
  return blocked;
}
#else
inline void driveSetup() {} inline bool driveLoop() { return false; } inline void driveCommand(float, float, float) {}
const bool driveOk = false; const uint8_t edgeMask = 0;
#endif
}  // namespace addons
