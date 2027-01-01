// Deskbot: screen-face robot head with pan + nod, controlled from a phone browser.
// Board: Waveshare ESP32-S3-Touch-LCD-1.69. Servos: 2x MG90S on GPIO17 (nod) / GPIO18 (pan).
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <FFat.h>
#include <LittleFS.h>
#include <Wire.h>
#include <Preferences.h>
#include <WiFiManager.h>
#include <Arduino_GFX_Library.h>
#include "Arduino_SH8601.h"   // screen chip of the first AMOLED 1.8 units; this copy comes from the display library's newer release
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include "pairlink.h"
#include "textclean.h"
// what a phone types (UTF-8, curly quotes, emoji) -> characters the screen font has. See textclean.h.
String plain(const String &in, size_t maxChars) {   // maxChars 3..200
  if (maxChars < 3) maxChars = 3; if (maxChars > 200) maxChars = 200;
  char out[256]; size_t n = textclean::clean(in.c_str(), in.length(), out, sizeof out, maxChars + 40);
  if (n > maxChars) {                               // too long: end on a whole word where one ends nearby, and show "..."
    size_t cut = maxChars - 3, sp = cut;
    while (sp > 0 && sp + 20 > cut && out[sp] != ' ' && out[sp] != '\n') sp--;
    if (sp > 0 && sp + 20 > cut) cut = sp;
    while (cut > 0 && (out[cut - 1] == ' ' || out[cut - 1] == '\n')) cut--;
    out[cut] = '.'; out[cut + 1] = '.'; out[cut + 2] = '.'; out[cut + 3] = 0;
  }
  return String(out);
}
#include "addons.h"
#include "config.h"
#include "page.h"
#if BOARD == 3
#include "src/vocat/VocatFace.h"   // the animated face of the 2.41-inch robot
#include "thumbs.h"                // the same, small, for the menu on the screen
#include "touchmenu.h"
#include "album.h"                 // the photo album
#include "esp32s3/rom/miniz.h"      // unpacker in the chip's own ROM
#include "gallery.h"               // pictures of its faces for the page, made by tests/make_gallery.py
#endif

// ------------------------------------------------------------------ display
#if BOARD == 1
Arduino_DataBus *bus = new Arduino_Wire(OLED_ADDR, 0x00, 0x40);
#if OLED_SH1106
Arduino_G *panel = new Arduino_SH1106(bus, GFX_NOT_DEFINED, SCREEN_W, SCREEN_H);
#else
Arduino_G *panel = new Arduino_SSD1306(bus, GFX_NOT_DEFINED, SCREEN_W, SCREEN_H);
#endif
Arduino_Canvas_Mono *gfx = new Arduino_Canvas_Mono(SCREEN_W, SCREEN_H, panel, 0, 0, true);
#define FSYS LittleFS
#elif BOARD == 3
Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
// Start-up sequence copied from the maker's own example for this unit (waveshareteam/ESP32-S3-Touch-AMOLED-2.41, 09_LVGL_Test).
// The display library's sequence for this chip adds two power-chip commands (0x5A, 0x5B) meant for another board; the maker never sends them.
static const uint8_t ws241_init_operations[] = {
    BEGIN_WRITE,
    WRITE_C8_D8, 0xFE, 0x20,
    WRITE_C8_D8, 0x26, 0x0A,
    WRITE_C8_D8, 0x24, 0x80,
    WRITE_C8_D8, 0xFE, 0x00,
    WRITE_C8_D8, 0x3A, 0x55,
    WRITE_C8_D8, 0xC2, 0x00,
    END_WRITE,
    DELAY, 10,
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x35,
    WRITE_C8_D8, 0x51, 0x00,
    END_WRITE,
    DELAY, 10,
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x11,
    END_WRITE,
    DELAY, 120,
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x29,
    END_WRITE,
    DELAY, 10,
    BEGIN_WRITE,
    WRITE_C8_D8, 0x51, 0xD0,
    END_WRITE};
class PanelWS241 : public Arduino_RM690B0 {
public:
  using Arduino_RM690B0::Arduino_RM690B0;
protected:
  void tftInit() override { _bus->sendCommand(0x01); delay(120); _bus->batchOperation(ws241_init_operations, sizeof(ws241_init_operations)); }
};
Arduino_GFX *panel = new PanelWS241(bus, GFX_NOT_DEFINED, 0, 450, 600, 16, 0, 16, 0);   // 450 lit columns start at column 16
Arduino_Canvas *gfx = new Arduino_Canvas(SCREEN_H, SCREEN_W, panel, 0, 0, AMOLED_FLIP ? 3 : 1);   // frame kept upright (450 x 600), drawn into sideways
static void screenBright(uint8_t b) { bus->beginWrite(); bus->writeC8D8(0x51, b); bus->endWrite(); }
uint8_t touchAddr = 0x38;              // FT6336
uint8_t unitRev = 0;                   // board version of the screen unit: 1 or 2; 0 = could not tell (set in screenResets)
#define FSYS FFat
#elif BOARD == 2
Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_GFX *panel = nullptr;          // made in setup(), once we know which screen chip this unit has
Arduino_Canvas *gfx = nullptr;         // off-screen frame in PSRAM, drawn lying on its side
Arduino_SH8601 *panelV1 = nullptr; Arduino_CO5300 *panelV2 = nullptr;
static void screenBright(uint8_t b) { if (panelV1) panelV1->setBrightness(b); if (panelV2) panelV2->setBrightness(b); }
uint8_t touchAddr = 0;                 // 0x38 = FT3168 (first version), 0x15 = CST820 (V2)
#define FSYS FFat
#else
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI, GFX_NOT_DEFINED);
Arduino_GFX *panel = new Arduino_ST7789(bus, LCD_RST, LCD_ROTATION, true /*IPS*/, 240, 280, 0, 20, 0, 20);
Arduino_Canvas *gfx = new Arduino_Canvas(SCREEN_W, SCREEN_H, panel);   // off-screen frame, lives in PSRAM
#define FSYS FFat
#endif
static inline int U(float v) { return (int)lroundf(v * SCREEN_H / 240.0f); }   // sizes are written for a 240-high screen and scaled
void chime(int a, int b, int c);
void saveState();
static void *bigAlloc(size_t n) { void *p = psramFound() ? ps_malloc(n) : nullptr; return p ? p : malloc(n); }

static const size_t IMG_BYTES = (size_t)SCREEN_W * SCREEN_H * 2;
uint16_t *imgBuf = nullptr;      // last picture pushed from a phone (RGB565, little endian)
size_t imgFill = 0, stageFill = 0;
uint16_t *imgStage = nullptr;  // an upload lands here first; a refused upload leaves the shown picture alone
File imgFile;

enum Mode { MODE_EYES, MODE_IMAGE, MODE_TEXT, MODE_COUNT, MODE_ALBUM };   // MODE_COUNT is the countdown; the page counts on this order
enum Mood { HAPPY, NEUTRAL, SLEEPY, SURPRISED, LOVE, WINK, SAD, MOOD_COUNT };
const char *MOOD_NAMES[MOOD_COUNT] = {"happy", "neutral", "sleepy", "surprised", "love", "wink", "sad"};
Mode mode = MODE_EYES;
Mood mood = HAPPY;
String message = "";
uint16_t eyeColor = 0x07FF;      // cyan
uint32_t moodUntil = 0;          // temporary moods fall back to HAPPY
bool dirty = true;

// ------------------------------------------------------------------- servos
struct Axis {
  int pin; int ch; float limit; float pos; float vel; float target;
  int trimUs; bool inverted; bool driving; uint32_t arrivedAt;
  float avgDt; bool restarted; float usedDt;   // usual step period; last step restarted from rest; step length the last step used
};
Axis pan = {PIN_PAN, 0, PAN_LIMIT_DEG, 0, 0, 0, 0, false, false, 0, 0, false, 0};
Axis nod = {PIN_NOD, 1, NOD_LIMIT_DEG, 0, 0, 0, 0, false, false, 0, 0, false, 0};
Preferences prefs;
static const int PWM_BITS = 14, PWM_HZ = 50;

void pwmAttach(Axis &a) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(a.pin, PWM_HZ, PWM_BITS);
#else
  ledcSetup(a.ch, PWM_HZ, PWM_BITS);
  ledcAttachPin(a.pin, a.ch);
#endif
}
void pwmWriteUs(Axis &a, int us) {
  uint32_t duty = (uint32_t)((uint64_t)us * ((1u << PWM_BITS) - 1) / 20000u);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(a.pin, duty);
#else
  ledcWrite(a.ch, duty);
#endif
}
int angleToUs(const Axis &a, float deg) {
  float d = a.inverted ? -deg : deg;
  float mid = (SERVO_MIN_US + SERVO_MAX_US) / 2.0f + a.trimUs;
  float usPerDeg = (SERVO_MAX_US - SERVO_MIN_US) / 180.0f;
  return constrain((int)lroundf(mid + d * usPerDeg), SERVO_MIN_US, SERVO_MAX_US);
}
void setTarget(Axis &a, float deg) { if (!isfinite(deg)) return;   // "nan" or "inf" from a web request would otherwise run the servo to its end stop
  bool n = (&a == &nod); a.target = constrain(deg, n ? -NOD_LIMIT_DOWN_DEG : -a.limit, n ? NOD_LIMIT_UP_DEG : a.limit); }

// trapezoid-ish motion: accelerate toward target, brake in time, never exceed MAX_SPEED
void stepAxis(Axis &a, float dt, bool mayRelease) {
  if (!isfinite(a.pos) || !isfinite(a.vel) || !isfinite(a.target)) { if (!isfinite(a.target)) a.target = 0; a.pos = a.target; a.vel = 0; }
  if (!(dt > 0.0f)) dt = 0.0f;                       // also catches NaN
  // a hold-up (upload, WiFi reconnect) is a gap far longer than the loop's usual period: the servo has stopped at its last
  // pulse meanwhile, so start again from rest rather than at full speed. A loop that is merely slow keeps moving.
  bool holdUp = dt > 0.06f && dt > 2.0f * a.avgDt;   // e.g. one 70 ms gap in a 20 ms loop: the servo caught up and stopped; no 14-degree jump
  a.avgDt = a.avgDt > 0.0f ? a.avgDt + ((dt < 1.0f ? dt : 1.0f) - a.avgDt) * 0.2f : (dt < 1.0f ? dt : 1.0f);
  a.restarted = holdUp;
  if (holdUp) { dt = 0.02f; a.vel = 0; }
  if (dt > 0.1f) dt = 0.1f;                          // a steadily slow loop: at most a 0.1 s step (the 6-degree limit below then applies)
  a.usedDt = dt;
  float err = a.target - a.pos;
  if (fabsf(err) < 0.15f && fabsf(a.vel) < 4.0f && fabsf(a.vel) <= MAX_ACCEL_DPS2 * dt * 1.001f) {   // settle, if that stop is itself gentle
    a.pos = a.target; a.vel = 0;
    if (a.driving && a.arrivedAt == 0) a.arrivedAt = millis();
    if (a.driving && mayRelease && millis() - a.arrivedAt > IDLE_RELEASE_MS) {
      pwmWriteUs(a, 0);            // 0 duty = pin held low = servo relaxes, no hum
      a.driving = false;
    } else if (a.driving) {
      pwmWriteUs(a, angleToUs(a, a.pos));
    }
    return;
  }
  a.arrivedAt = 0;
  // speed limit for this step: top speed, but never more than MAX_JUMP_DEG of commanded angle in one step (a slow loop
  // otherwise makes the servo jerk from pulse to pulse)
  float A = MAX_ACCEL_DPS2, budget = A * dt;          // how much the speed may change in this step
  float vMax = MAX_SPEED_DPS;
  if (dt > 0.0f && MAX_JUMP_DEG / dt < vMax) vMax = MAX_JUMP_DEG / dt;
  if (fabsf(a.vel) > vMax) {
    float drop = fabsf(a.vel) - vMax;
    if (drop > budget) { a.vel = 0; a.restarted = true; }   // a step this long: the servo could not keep up and has stopped
    else { a.vel = a.vel > 0 ? vMax : -vMax; budget -= drop; }   // at its last pulse, so go on from rest as after a hold-up
  }
  float v0 = a.vel + (a.vel > 0 ? 1.0f : -1.0f) * (A * dt - budget);   // speed at the start of the step, before any capping
  float dir = err >= 0 ? 1.0f : -1.0f;
  // the fastest speed from which the head can still stop exactly on the target, counting the distance covered during this step
  float vStop = -A * dt + sqrtf(A * A * dt * dt + 2.0f * A * fabsf(err));
  float want = dir * (vStop < vMax ? vStop : vMax);
  a.vel += constrain(want - a.vel, -budget, budget);
  a.vel = constrain(a.vel, -vMax, vMax);
  a.pos += a.vel * dt;
  // reached it while moving toward it: stop on it only if that stop is gentle (a new target can land just ahead of a moving
  // head); otherwise carry on braking, pass it a little and come back. That little is always inside the limits: the head
  // was already slow enough to stop before its previous target, which was inside them.
  if ((a.target - a.pos) * dir <= 0 && a.vel * dir >= 0 && fabsf(v0) <= A * dt * 1.001f) { a.pos = a.target; a.vel = 0; }
  a.driving = true;
  pwmWriteUs(a, angleToUs(a, a.pos));
}

void setInverted(Axis &a, bool v) { a.inverted = v; a.pos = -a.pos; a.vel = -a.vel; a.driving = true; a.arrivedAt = 0; }   // same pulse, new meaning

// ---------------------------------------------------------------- gestures
struct Step { float pan, nod; uint16_t ms; };     // ms: pause after the head arrives, before the next step
const Step G_YES[]   = {{NAN, 15, 0}, {NAN, -10, 0}, {NAN, 15, 0}, {NAN, -10, 0}, {NAN, 0, 0}};
const Step G_NO[]    = {{22, NAN, 0}, {-22, NAN, 0}, {22, NAN, 0}, {-22, NAN, 0}, {0, NAN, 0}};
const Step G_HELLO[] = {{0, 20, 150}, {25, 10, 60}, {-25, 10, 60}, {0, 0, 0}};
const Step G_LOVE[]  = {{0, 15, 100}, {12, 15, 0}, {-12, 15, 0}, {12, 15, 0}, {-12, 15, 0}, {0, 0, 0}};
const Step *gSteps = nullptr; int gCount = 0, gIndex = 0; uint32_t gNextAt = 0, gStepAt = 0; bool gWaitArrive = false;
float gBasePan = 0, gBaseNod = 0;
#define PLAY(g) startGesture(g, sizeof(g) / sizeof(g[0]))
// gNextAt starts at now, not 0: after 24.9 days of uptime a signed compare with 0 would wait 24.8 days more
void startGesture(const Step *s, int n) { gSteps = s; gCount = n; gIndex = 0; gNextAt = millis(); gWaitArrive = false; gBasePan = pan.target; gBaseNod = nod.target; }
bool atTarget(const Axis &a) { return a.pos == a.target && a.vel == 0; }
void runGesture() {
  if (!gSteps) return;
  if (gWaitArrive) {                                 // wait for the last step's move to finish (at most 2 s, in case a hand holds the head)
    if (!(atTarget(pan) && atTarget(nod)) && millis() - gStepAt < 2000) return;
    gWaitArrive = false; gNextAt = millis() + gSteps[gIndex - 1].ms;
  }
  if ((int32_t)(millis() - gNextAt) < 0) return;
  if (gIndex >= gCount) { gSteps = nullptr; return; }
  const Step &s = gSteps[gIndex++];
  if (!isnan(s.pan)) setTarget(pan, s.pan);
  if (!isnan(s.nod)) setTarget(nod, s.nod);
  gStepAt = millis(); gWaitArrive = true;
}

// idle life: small glances every few seconds while showing eyes
uint32_t glanceAt = 0, glanceGap = 8000; bool idleMotion = true; uint32_t lastCommand = 0;
float lookX = 0, lookY = 0;       // pupil offset, -1..1
// clock: the phone tells the robot its time zone; the time itself comes from the internet. The phone also sends its next
// few clock changes (summer time), so quiet hours and the countdown follow them without anyone opening the page again.
int tzMin = 0, quietFrom = -1, quietTo = -1; bool quietActive = false; bool tzSet = false;
const int TZ_MAX = 6; long tzAt[TZ_MAX]; int tzTo[TZ_MAX]; int tzN = 0; String tzRaw = "";
long cdAt = 0, cdDay = -1; String cdLabel = "";      // cdDay: the target date as days since 1 Jan 1970 (a calendar date, no zone)
bool timeOk() { return time(nullptr) > 1600000000L; }
int tzMinAt(long t) { int m = tzMin; for (int i = 0; i < tzN; i++) if (t >= tzAt[i]) m = tzTo[i]; return m; }
void tzParse(const String &raw) {                 // "time,offset;time,offset" - times rising, offsets in minutes; bad entries end the list
  tzN = 0; tzRaw = ""; long last = 0; int i = 0;
  while (i < (int)raw.length() && tzN < TZ_MAX) {
    int semi = raw.indexOf(';', i); if (semi < 0) semi = raw.length();
    String e = raw.substring(i, semi); int comma = e.indexOf(',');
    if (comma <= 0) break;
    long t = atol(e.substring(0, comma).c_str()); long o = atol(e.substring(comma + 1).c_str());
    if (t <= last || t < 1600000000L || o < -840 || o > 840) break;
    tzAt[tzN] = t; tzTo[tzN] = (int)o; tzN++; last = t; i = semi + 1;
  }
  for (int k = 0; k < tzN; k++) tzRaw += (k ? ";" : "") + String(tzAt[k]) + "," + String(tzTo[k]);
}
int localMinutes() { if (!timeOk()) return -1; long n = (long)time(nullptr); long t = n + (long)tzMinAt(n) * 60; return (int)(((t % 86400L) + 86400L) % 86400L / 60); }
bool quietAt(int nowMin, int from, int to) {       // from == to or either unset = never. Handles a span across midnight.
  if (nowMin < 0 || from < 0 || to < 0 || from == to) return false;
  return from < to ? (nowMin >= from && nowMin < to) : (nowMin >= from || nowMin < to);
}
const long DAYS_OVER = -2;                       // the target day has ended
long dayOfAt(long at) { return (long)(((int64_t)at + (int64_t)tzMinAt(at) * 60 + 43200) / 86400); }   // older pages send only "at"
long daysFor(long at, long day) {                // calendar days from today (in the robot's own zone) to that date: 0 = today
  long n = (long)time(nullptr), d = at - n;
  if (!tzSet) {                                  // no time zone yet: whole 24-hour days (off by one near midnight on a clock-change day)
    if (d > 0) return (d + 86399L) / 86400L;
    return n - at < 86400L ? 0 : DAYS_OVER;
  }
  int64_t today = ((int64_t)n + (int64_t)tzMinAt(n) * 60) / 86400;
  int64_t k = (int64_t)(day >= 0 ? day : dayOfAt(at)) - today;   // 64-bit sums: a date near the 2038 limit must not wrap round
  return k > 0 ? (long)k : k == 0 ? 0 : DAYS_OVER;
}
long daysLeft() { if (!timeOk() || cdAt <= 0) return -1; return daysFor(cdAt, cdDay); }
void idleLife() {
  if (!idleMotion || gSteps || mode != MODE_EYES || quietActive) return;
  if (millis() - lastCommand < 6000 || millis() - glanceAt < glanceGap) return;
  setTarget(pan, random(-35, 36));
  setTarget(nod, random(-8, 15));
  lookX = random(-10, 11) / 10.0f; lookY = random(-6, 7) / 10.0f;
  glanceAt = millis(); glanceGap = random(4000, 11000);
}

// --------------------------------------------------------------------- face
uint32_t blinkAt = 0, blinkGap = 3000, blinkStart = 0;
float blinkAmount() {             // 0 = open, 1 = closed
  uint32_t now = millis();
  if (blinkStart == 0 && now - blinkAt >= blinkGap) blinkStart = now;
  if (blinkStart == 0) return 0;
  float t = (now - blinkStart) / 160.0f;
  if (t >= 1) { blinkStart = 0; blinkAt = now; blinkGap = random(2200, 6000); return 0; }
  return t < 0.5f ? t * 2 : (1 - t) * 2;
}
void heart(int cx, int cy, int r, uint16_t c) {
  gfx->fillCircle(cx - r / 2, cy - r / 4, r / 2 + 1, c);
  gfx->fillCircle(cx + r / 2, cy - r / 4, r / 2 + 1, c);
  gfx->fillTriangle(cx - r, cy, cx + r, cy, cx, cy + r + r / 4, c);
}
// burn-in care: an AMOLED pixel that shows the same light for hours wears faster than its neighbours. Everything except a
// full-screen picture is drawn up to 3 pixels off centre, moving one step round a small square every two minutes.
int orbX = 0, orbY = 0;
bool orbitStep(uint32_t now) {                    // true when the position changed
  static const int8_t P[8][2] = {{0, 0}, {3, 0}, {3, 3}, {0, 3}, {-3, 3}, {-3, 0}, {-3, -3}, {0, -3}};
  static uint32_t lastAt = 0; static uint8_t i = 0;
  if (now - lastAt < 120000UL) return false;
  lastAt = now; i = (i + 1) & 7; orbX = P[i][0]; orbY = P[i][1]; return true;
}
void drawEyes() {
  gfx->fillScreen(0x0000);
  float b = blinkAmount();
  int ew = U(62), eh = U(86), gap = U(44), cy = U(104);
  int px = (int)(lookX * U(10)) + orbX, py = (int)(lookY * U(8)) + orbY;
  float t = millis() / 1000.0f;
  for (int side = -1; side <= 1; side += 2) {
    int cx = SCREEN_W / 2 + side * (gap / 2 + ew / 2) + px;
    int h = eh; int y = cy + py;
    if (mood == LOVE) { int r = U(30) + (int)(U(4) * sinf(t * 6)); heart(cx, y - U(6), r, 0xF8B2); continue; }
    if (mood == SLEEPY) h = U(16);
    if (mood == SURPRISED) { gfx->fillCircle(cx, y, U(40), eyeColor); gfx->fillCircle(cx, y, U(16), 0x0000); continue; }
    if (mood == WINK && side == 1) h = U(10);
    h = max(max(2, U(8)), (int)(h * (1.0f - 0.92f * b)));
    gfx->fillRoundRect(cx - ew / 2, y - h / 2, ew, h, min(U(22), h / 2), eyeColor);
    if (mood == HAPPY && h > U(30)) gfx->fillRect(cx - ew / 2 - 2, y + h / 6, ew + 4, h, 0x0000), gfx->fillCircle(cx, y + h / 6 + U(30), U(34), 0x0000);  // smiling arc
    if (mood == SAD && h > U(30)) gfx->fillTriangle(cx - side * (ew / 2 + 2), y - h / 2 - 2, cx + side * (ew / 2 + 2), y - h / 2 - 2, cx - side * (ew / 2 + 2), y - h / 2 + U(30), 0x0000);
  }
  // mouth
  int my = U(190) + (py - orbY) / 2 + orbY, mx = SCREEN_W / 2 + (px - orbX) / 2 + orbX;
  if (mood == SURPRISED) gfx->fillCircle(mx, my, U(11), eyeColor), gfx->fillCircle(mx, my, U(6), 0x0000);
  else if (mood == SAD) gfx->drawArc(mx, my + U(14), U(16), U(13), 200, 340, eyeColor);
  else if (mood == SLEEPY) gfx->fillRoundRect(mx - U(10), my, U(20), max(1, U(4)), 1, eyeColor);
  else gfx->drawArc(mx, my - U(8), U(18), U(14), 20, 160, eyeColor);
  if (mood == LOVE) for (int i = 0; i < 3; i++) {                     // floating hearts
    float ph = fmodf(t * 0.6f + i * 0.33f, 1.0f);
    heart(SCREEN_W / 7 + i * SCREEN_W * 5 / 14, (int)(U(230) - ph * SCREEN_H), max(2, U(8)), 0xF8B2);
  }
}
#if BOARD == 3
#include "cloud.h"                 // control from anywhere, through a private website
// The new face. It is drawn lying on its side by src/vocat; the panel is upright, so each changed tile column is turned a quarter and
// sent by itself. Sending only what changed, on the other processor core while the next frame is being drawn, is what keeps this quick.
// While faceBusy() nobody else may talk to the screen: call faceWait() first.
bool faceOk = false;
uint32_t faceDrawMs = 0, faceSendMs = 0;              // the last frame, for /api/state
static TaskHandle_t faceTask = nullptr; static SemaphoreHandle_t faceIdle = nullptr;
static uint16_t *faceStrip = nullptr; static const uint16_t *facePx = nullptr; static uint32_t faceTiles[SCREEN_H / 30];
void faceWait() { if (faceIdle) { xSemaphoreTake(faceIdle, portMAX_DELAY); xSemaphoreGive(faceIdle); } }
static void faceSend() {
  const int T = vocat::tilePx(), ROWS = SCREEN_H / T, COLS = SCREEN_W / T;
  for (int tx = 0; tx < COLS; tx++) {
    int r0 = -1, r1 = -1;
    for (int ty = 0; ty < ROWS; ty++) if (faceTiles[ty] >> tx & 1) { if (r0 < 0) r0 = ty; r1 = ty; }
    if (r0 < 0) continue;
    const int y0 = r0 * T, h = (r1 - r0 + 1) * T, x0 = tx * T;   // lying down: T wide, h high. On the panel: h wide, T high.
    for (int y = 0; y < h; y++) {
      const uint16_t *s = facePx + (y0 + y) * SCREEN_W + x0;
#if AMOLED_FLIP
      uint16_t *d = faceStrip + (T - 1) * h + y; for (int x = 0; x < T; x++, d -= h) *d = s[x];
#else
      uint16_t *d = faceStrip + (h - 1 - y); for (int x = 0; x < T; x++, d += h) *d = s[x];
#endif
    }
#if AMOLED_FLIP
    panel->draw16bitRGBBitmap(y0, SCREEN_W - x0 - T, faceStrip, h, T);
#else
    panel->draw16bitRGBBitmap(SCREEN_H - y0 - h, x0, faceStrip, h, T);
#endif
  }
}
static void faceSendTask(void *) {
  for (;;) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); uint32_t t0 = millis(); faceSend(); faceSendMs = millis() - t0; xSemaphoreGive(faceIdle); }
}
bool faceBegin() {
  faceStrip = (uint16_t *)heap_caps_malloc(vocat::tilePx() * SCREEN_H * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!faceStrip || !vocat::begin(esp_random())) return false;
  faceIdle = xSemaphoreCreateBinary(); if (!faceIdle) return false;
  xSemaphoreGive(faceIdle);
  return xTaskCreatePinnedToCore(faceSendTask, "face", 4096, nullptr, 1, &faceTask, 0) == pdPASS;
}
void drawFace(uint8_t home) {
  static float lx = 0, ly = 0;
  vocat::setHome(home); vocat::setLively(idleMotion); vocat::shift(orbX, orbY);
  if (lx != lookX || ly != lookY) { lx = lookX; ly = lookY; vocat::lookAt(lx, ly); }
  uint32_t t0 = millis(); vocat::frame(t0); faceDrawMs = millis() - t0;    // the frame before may still be on its way out: it is another picture
  xSemaphoreTake(faceIdle, portMAX_DELAY);                                  // given back by the sender
  facePx = vocat::pixels(); for (int ty = 0; ty < SCREEN_H / vocat::tilePx(); ty++) faceTiles[ty] = vocat::changedTiles(ty);
  xTaskNotifyGive(faceTask);
}
// The "Phone" screen: the code that connects a phone to this robot through the website.
bool phoneOpen = false; uint32_t phoneAt = 0; int phoneShown = -1;
extern volatile bool setupOpen;
void phoneShow() { cloud::showCode(); phoneOpen = true; phoneAt = millis(); phoneShown = -1; }
void phoneClose() { phoneOpen = false; cloud::hideCode(); dirty = true; faceWait(); vocat::invalidate(); }
static void phoneLine(const char *t, int size, int y, uint16_t c) { gfx->setTextSize(size); gfx->setTextColor(c); gfx->setCursor((SCREEN_W - (int)strlen(t) * 6 * size + size) / 2, y); gfx->print(t); }
void phoneFrame() {                                   // instead of render() while it is open
  uint32_t now = millis(); static uint32_t doneAt = 0;
  int k = cloud::pairedNow ? 3 : WiFi.status() != WL_CONNECTED ? 0 : !cloud::online ? 1 : 2;
  if (k != 3 && now - phoneAt > cloud::CODE_MS) { phoneClose(); return; }
  if (k == 3 && phoneShown == 3 && now - doneAt > 2500) { cloud::pairedNow = false; phoneClose(); mode = MODE_EYES; vocat::show("Starstruck"); return; }
  if (k == phoneShown) return;
  phoneShown = k; doneAt = now; faceWait(); gfx->fillScreen(0x0000); gfx->setTextWrap(false);
  phoneLine(k == 3 ? "Connected!" : "Control me from your phone", 3, k == 3 ? 200 : 30, 0xE3C7);
  if (k == 0) { phoneLine("I have no WiFi yet.", 3, 140, 0xFFFF); phoneLine("On your phone, join the WiFi", 2, 210, 0xFFFF); phoneLine(SETUP_AP_NAME, 4, 245, 0xFFFF); phoneLine("Not in the list? Unplug me and plug me in again.", 2, 310, 0x8C71); }
  if (k == 1) phoneLine("Going online...", 3, 200, 0xFFFF);
  if (k == 2) { phoneLine("1. Open this page:", 2, 100, 0xFFFF); phoneLine(CLOUD_PAGE, 4, 132, 0x07FF); phoneLine("2. Type this code:", 2, 190, 0xFFFF); phoneLine(cloud::code, 10, 235, 0xFFFF); }
  if (k != 3) phoneLine("Tap: close     Hold: disconnect all phones", 2, 410, 0x8C71);
  gfx->flush();
}
// The picture menu on the robot's own screen (touchmenu.h has the layout and the gestures).
touchui::Menu menu; bool menuOpen = false, menuDirty = false; uint32_t menuAt = 0, pickedAt = 0;
uint8_t touchMap = AMOLED_FLIP ? 1 : 0; int tapRawX = -1, tapRawY = -1, tapX = -1, tapY = -1; uint32_t tapCount = 0;   // the last touch, for /api/state
static uint16_t *thumbPicture(int i) {
  static tinfl_decompressor *z = nullptr; static uint16_t *px = nullptr;
  if (i < 0 || i >= GALLERY_COUNT) return nullptr;
  if (!z) z = (tinfl_decompressor *)heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM);   // 11 KB: too big for the stack
  if (!px) px = (uint16_t *)heap_caps_malloc(THUMB_W * THUMB_H * 2, MALLOC_CAP_SPIRAM);
  if (!z || !px) return nullptr;
  size_t in = THUMB_AT[i + 1] - THUMB_AT[i], out = THUMB_W * THUMB_H * 2; tinfl_init(z);
  tinfl_status st = tinfl_decompress(z, THUMB_DATA + THUMB_AT[i], &in, (mz_uint8 *)px, (mz_uint8 *)px, &out, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  return st == TINFL_STATUS_DONE && out == THUMB_W * THUMB_H * 2 ? px : nullptr;
}
static const char *showName(int i) { return i < vocat::actCount() ? vocat::actName(i) : vocat::faceName(i - vocat::actCount()); }
void menuShow() { menu.acts = vocat::actCount(); menu.faces = vocat::faceCount(); menu.picked = -1; menuOpen = menuDirty = true; menuAt = millis(); }
void menuClose() { if (!menuOpen) return; menuOpen = false; menu.picked = -1; dirty = true; faceWait(); vocat::invalidate(); }
void menuFrame() {                                    // instead of render() while the menu is open
  uint32_t now = millis();
  if (menuDirty) { menuDirty = false; faceWait(); touchui::draw(gfx, menu, THUMB_W, THUMB_H, thumbPicture, showName); gfx->flush(); if (menu.picked >= 0) pickedAt = millis(); return; }
  if (menu.picked >= 0) { if (now - pickedAt > 150) { int k = menu.picked; menuClose(); mode = MODE_EYES; vocat::show(showName(k)); } return; }
  if (now - menuAt > 30000) menuClose();              // nobody is choosing: back to what was on the screen
}
#endif
void drawText() {
  gfx->fillScreen(0x0000);
  gfx->setTextColor(0xFFFF); gfx->setTextWrap(false);
  // pick the biggest built-in font scale that fits, wrap on spaces
  const int szMin = SCREEN_H >= 200 ? 2 : 1;
  for (int sz = SCREEN_H >= 200 ? 5 : 3; sz >= szMin; sz--) {
    int cols = (SCREEN_W - 6) / (6 * sz), rows = (SCREEN_H - 6) / (8 * sz + 4);   // 3 px spare each side for the drift
    String lines[24]; int n = 0; String cur = ""; String word = ""; bool fits = true;
    String m = message + " ";
    for (unsigned i = 0; i < m.length() && fits; i++) {
      char c = m[i];
      if (c == ' ' || c == '\n') {
        if ((int)word.length() > cols && sz > szMin) { fits = false; break; }
        while ((int)word.length() > cols) {           // smallest size and still too long (a link, "hahaha..."): split it
          if (cur.length()) { if (n >= 23) { fits = false; break; } lines[n++] = cur; cur = ""; }
          if (n >= 23) { fits = false; break; }
          lines[n++] = word.substring(0, cols); word = word.substring(cols);
        }
        if (!fits) break;
        if ((int)(cur.length() + word.length() + (cur.length() ? 1 : 0)) > cols) { if (n >= 23) { fits = false; break; } lines[n++] = cur; cur = word; }
        else cur += (cur.length() ? " " : "") + word;
        word = "";
        if (c == '\n') { if (n >= 23) { fits = false; break; } lines[n++] = cur; cur = ""; }
      } else word += c;
    }
    if (cur.length()) lines[n++] = cur;
    if (!fits || n > rows) { if (sz > szMin) continue;
      int last = min(n, rows) - 1;                  // smallest size and still too much: say so on the last line shown
      if (last >= 0) { String &L = lines[last]; if ((int)L.length() > cols - 3) L = L.substring(0, cols - 3); L += "..."; } }
    gfx->setTextSize(sz);
    int lh = 8 * sz + 4, y0 = (SCREEN_H - min(n, rows) * lh) / 2 + orbY;
    for (int i = 0; i < n && i < rows; i++) {
      gfx->setCursor((SCREEN_W - (int)lines[i].length() * 6 * sz) / 2 + orbX, y0 + i * lh);
      gfx->print(lines[i]);
    }
    return;
  }
}
void drawImage() {
  if (imgBuf && imgFill >= IMG_BYTES) {
#if SCREEN_MONO
    gfx->fillScreen(0x0000);          // the phone already reduced the picture to pure black and white dots
    for (int y = 0; y < SCREEN_H; y++) for (int x = 0; x < SCREEN_W; x++) if (imgBuf[y * SCREEN_W + x] & 0x0400) gfx->drawPixel(x, y, 0xFFFF);
#else
    gfx->draw16bitRGBBitmap(0, 0, imgBuf, SCREEN_W, SCREEN_H);
#endif
  } else { gfx->fillScreen(0x0000); gfx->setTextSize(SCREEN_MONO ? 1 : 2); gfx->setTextColor(0xFFFF); gfx->setCursor(SCREEN_W / 7 + orbX, SCREEN_H / 2 - 8 + orbY); gfx->print("no picture yet"); }
}
#if BOARD == 3
void drawAlbum() {
  if (album::load()) { gfx->draw16bitRGBBitmap(0, 0, album::px, SCREEN_W, SCREEN_H); album::shownAt = millis(); return; }
  gfx->fillScreen(0x0000); gfx->setTextSize(3); gfx->setTextColor(0xFFFF); gfx->setCursor(SCREEN_W / 7 + orbX, SCREEN_H / 2 - 8 + orbY);
  gfx->print(album::count ? "this photo is broken" : "no photos yet"); album::shownAt = millis();
}
void albumShow() { if (mode == MODE_ALBUM) album::turn(1); mode = MODE_ALBUM; moodUntil = 0; dirty = true; saveState(); }   // asked for again: the next photo
#endif
void drawCountdown() {
  gfx->fillScreen(0x0000); gfx->setTextColor(0xFFFF);
  long d = daysLeft();
  String n = d < 0 ? String("?") : String(d), l = d == 0 ? String("today! ") + cdLabel : String(d == 1 ? "day " : "days ") + cdLabel;
  int sz = SCREEN_MONO ? 5 : 11, ls = SCREEN_MONO ? 1 : 2;
  while (sz > 1 && (int)n.length() * 6 * sz > SCREEN_W) sz--;
  int maxc = (SCREEN_W - 6) / (6 * ls); if ((int)l.length() > maxc) l = l.substring(0, maxc);
  gfx->setTextSize(sz); gfx->setCursor((SCREEN_W - (int)n.length() * 6 * sz) / 2 + sz / 2 + orbX, (SCREEN_MONO ? 4 : 40) + orbY); gfx->print(n);
  gfx->setTextSize(ls); gfx->setCursor((SCREEN_W - (int)l.length() * 6 * ls) / 2 + orbX, (SCREEN_MONO ? 52 : 160) + orbY); gfx->print(l);
}
void render() {
  if (mode == MODE_COUNT && (cdAt <= 0 || daysLeft() == DAYS_OVER)) { mode = MODE_EYES; dirty = true; saveState(); }   // cleared or over: never draw "?" for it
  bool waitTime = mode == MODE_COUNT && daysLeft() == -1;          // countdown set but no internet time yet: the eyes, not a "?"
  if (mode == MODE_EYES || waitTime) { Mood keep = mood; if (quietActive && !moodUntil) mood = SLEEPY; 
#if BOARD == 3
    if (faceOk) drawFace(quietActive && !moodUntil ? vocat::H_ASLEEP : (uint8_t)mood); else
#endif
    { drawEyes(); gfx->flush(); }
    mood = keep; if (waitTime) dirty = true; }
  else if (dirty) {
#if BOARD == 3
    if (faceOk) { faceWait(); vocat::invalidate(); }  // the eyes' next frame must cover this picture completely
#endif
#if BOARD == 3
    if (mode == MODE_ALBUM) drawAlbum(); else
#endif
    if (mode == MODE_IMAGE) drawImage(); else if (mode == MODE_COUNT) drawCountdown(); else drawText(); gfx->flush(); dirty = false; }
}
void splash(const String &l1, const String &l2) {
  static uint8_t k = 0; static const int8_t P[8][2] = {{0, 0}, {3, 0}, {3, 3}, {0, 3}, {-3, 3}, {-3, 0}, {-3, -3}, {0, -3}};
  const int sx = P[k & 7][0], sy = P[k & 7][1]; k++;   // drift: this screen can stay up for hours while the router is down
  gfx->fillScreen(0x0000); gfx->setTextColor(0xFFFF); gfx->setTextSize(SCREEN_MONO ? 1 : 2);
  gfx->setCursor((SCREEN_MONO ? 3 : 10) + sx, U(90) + sy); gfx->print(l1); gfx->setCursor((SCREEN_MONO ? 3 : 10) + sx, U(90) + (SCREEN_MONO ? 14 : 35) + sy); gfx->print(l2);
#if BOARD == 3
  gfx->setTextSize(3); gfx->setCursor(10 + sx, SCREEN_H - 40 + sy); gfx->print(unitRev ? (unitRev == 1 ? "screen board V1" : "screen board V2") : "screen board ?"); gfx->print(touchAddr ? "  touch ok" : "  no touch");
#endif
  gfx->flush();
}

// ------------------------------------------------------------------ storage
void saveState() {
  prefs.putUChar("mode", mode); prefs.putUChar("mood", mood); prefs.putString("msg", message);
  prefs.putUShort("eye", eyeColor); prefs.putBool("idle", idleMotion);
}
void loadImageFromFlash() {
  File f = FSYS.open("/face.raw", "r");
  if (f && f.size() == IMG_BYTES) imgFill = f.read((uint8_t *)imgBuf, IMG_BYTES);
  if (f) f.close();
}

void loadModeMood() {                             // saved mode and mood, checked as bytes before they become enums
  uint8_t md = prefs.getUChar("mode", MODE_EYES), mo = prefs.getUChar("mood", HAPPY);
  mode = md <= (BOARD == 3 ? MODE_ALBUM : MODE_COUNT) ? (Mode)md : MODE_EYES; mood = mo < MOOD_COUNT ? (Mood)mo : HAPPY;
}
void react(Mood m, uint32_t ms) { mood = m; moodUntil = millis() + ms; mode = MODE_EYES; }
bool playNamed(const String &g) {
#if BOARD == 3
  if (faceOk && mode == MODE_EYES && !quietActive) { if (g == "yes") vocat::show("Yes"); else if (g == "no") vocat::show("No"); }   // the eyes nod along
#endif
  if (g == "yes") PLAY(G_YES); else if (g == "no") PLAY(G_NO); else if (g == "hello") { PLAY(G_HELLO); react(HAPPY, 2500); addons::armsPlay("wave"); }
  else if (g == "love") { PLAY(G_LOVE); react(LOVE, 6000); addons::armsPlay("hug"); addons::glowPulse(0xFF3070, 6000); } else return false;
  return true;
}
bool setMoodNamed(const String &m) {
  for (int i = 0; i < MOOD_COUNT; i++) if (m == MOOD_NAMES[i]) { mood = (Mood)i; moodUntil = 0; mode = MODE_EYES; return true; }
  return false;
}

// ---------------------------------------------------------------- pair link
WiFiClientSecure pairNet;
PubSubClient mqtt(pairNet);
pairlink::Receiver pairRx;
String pairCode, pairBroker, pairTopic;
uint32_t selfId = 0, pairTriedAt = 0, pairWait = 0, pairLastHello = 0, partnerSeenAt = 0;
uint8_t *txImg = nullptr; size_t txFill = 0; int txChunk = -1; uint16_t txTransfer = 0; bool txGot = false;
uint8_t pairPkt[pairlink::MAX_PACKET];
bool pairSend(pairlink::Type t, const char *body = nullptr) {
  if (!mqtt.connected()) return false;
  size_t n = pairlink::encode(pairPkt, sizeof pairPkt, selfId, t, body);
  return n && mqtt.publish(pairTopic.c_str(), pairPkt, n);
}
void onPairMessage(char *, uint8_t *payload, unsigned int len) {
  uint8_t t = pairRx.handle(payload, len);
  if (!t) return;
  partnerSeenAt = millis(); lastCommand = millis();
  if (t == pairlink::POKE) { react(LOVE, 6000); addons::glowPulse(0xFF3070, 6000); if (!quietActive) { PLAY(G_LOVE); chime(1568, 1319, 1568); addons::armsPlay("hug"); } }   // overnight: hearts only, no motors, no sound
  else if (t == pairlink::MOVE) { float a, b; if (!quietActive && pairlink::parseMove(pairRx.text, a, b)) { gSteps = nullptr; setTarget(pan, a); setTarget(nod, b); } }
  else if (t == pairlink::TEXT) { String m = plain(String(pairRx.text), 160); if (m.length()) { message = m; mode = MODE_TEXT; dirty = true; saveState(); PLAY(G_HELLO); } }   // nothing showable: ignored
  else if (t == pairlink::MOOD) { if (setMoodNamed(pairRx.text)) saveState(); }
  else if (t == pairlink::GESTURE) { if (!playNamed(pairRx.text)) addons::armsPlay(pairRx.text); }
  else if (t == pairlink::IMAGE && imgBuf) {
#if SCREEN_MONO
    pairlink::toMono((const uint16_t *)pairRx.img, imgBuf, SCREEN_W, SCREEN_H); imgFill = IMG_BYTES;
#else
#if SCREEN_W == 280 && SCREEN_H == 240
    pairlink::upscale2x((const uint16_t *)pairRx.img, imgBuf); imgFill = IMG_BYTES;
#else
    pairlink::scaleTo((const uint16_t *)pairRx.img, imgBuf, SCREEN_W, SCREEN_H); imgFill = IMG_BYTES;
#endif
#endif
    File f = FSYS.open("/face.raw", "w"); if (f) { f.write((uint8_t *)imgBuf, IMG_BYTES); f.close(); }
    mode = MODE_IMAGE; dirty = true; saveState(); PLAY(G_HELLO);
  }
}
void pairConfigure() {
  mqtt.disconnect();
  pairTopic = "deskbot/" + pairCode;
  mqtt.setServer(pairBroker.c_str(), PAIR_PORT);
  pairWait = 0;                                     // try at once
}
void pairLoop() {
  if (!pairlink::validCode(pairCode.c_str()) || WiFi.status() != WL_CONNECTED) return;
  uint32_t now = millis();
  if (!mqtt.connected()) {
    if (now - pairTriedAt < pairWait || gSteps) return;   // never start a (blocking) connect mid-gesture
    pairTriedAt = now; pairWait = 20000;
    String id = String(ROBOT_NAME "-") + String(selfId, HEX);
    if (mqtt.connect(id.c_str())) { mqtt.subscribe(pairTopic.c_str()); pairSend(pairlink::HELLO); pairLastHello = now; }
    return;
  }
  mqtt.loop();
  if (now - pairLastHello > 60000) { pairLastHello = now; pairSend(pairlink::HELLO); }
  if (txChunk >= 0) {                                   // one picture chunk per pass keeps the robot responsive
    size_t n = pairlink::encodeChunk(pairPkt, sizeof pairPkt, selfId, txTransfer, txChunk, txImg);
    if (n && mqtt.publish(pairTopic.c_str(), pairPkt, n)) { if (++txChunk >= pairlink::CHUNKS) txChunk = -1; }
    else txChunk = -1;
  }
}

// ---------------------------------------------------------------- motion task
uint32_t lastStep = 0, lastFrame = 0;
// timing, for checking the real robot: average and worst gap over the last finished 10 s window, for the main loop
// (it redraws the screen, so it is slow on the big screens) and for the head's own 20 ms motion task
struct Timing { uint32_t winAt = 0, sum = 0, n = 0, mx = 0, avgShown = 0, maxShown = 0, last = 0; };
Timing loopT, stepT;
void timeNote(Timing &t, uint32_t now) {
  if (!t.last) { t.last = now; t.winAt = now; return; }      // first call: nothing to measure yet
  uint32_t ms = now - t.last; t.last = now;
  t.sum += ms; t.n++; if (ms > t.mx) t.mx = ms;
  if (now - t.winAt >= 10000) { t.avgShown = t.n ? t.sum / t.n : 0; t.maxShown = t.mx; t.sum = t.n = t.mx = 0; t.winAt = now; }
}
void durNote(Timing &t, uint32_t now, uint32_t ms) {       // records a duration (e.g. one screen redraw)
  if (!t.winAt) t.winAt = now;
  t.sum += ms; t.n++; if (ms > t.mx) t.mx = ms;
  if (now - t.winAt >= 10000) { t.avgShown = t.n ? t.sum / t.n : 0; t.maxShown = t.mx; t.sum = t.n = t.mx = 0; t.winAt = now; }
}
uint32_t lpAvgShown = 0, lpMaxShown = 0, stAvgShown = 0, stMaxShown = 0;
SemaphoreHandle_t motionLock = nullptr;          // held while a step runs, and while the web page reverses a servo or changes a trim
void motionTask(void *) {
  uint32_t prev = millis();
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(20) + 1);          // at least 20 ms after the last step (+1 tick: a wait that starts mid-tick can end
                                                // 19.x ms later): the servo must never get two new angles within one 20 ms pulse period
    uint32_t now = millis(); float dt = (now - prev) / 1000.0f; prev = now;
    timeNote(stepT, now); stAvgShown = stepT.avgShown; stMaxShown = stepT.maxShown;
    xSemaphoreTake(motionLock, portMAX_DELAY);
    stepAxis(pan, dt, true);
    stepAxis(nod, dt, NOD_HOLD ? false : fabsf(nod.pos) <= NOD_RELEASE_WINDOW_DEG);
    xSemaphoreGive(motionLock);
  }
}
void startMotionTask() {
  motionLock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(motionTask, "motion", 4096, nullptr, 3, nullptr, 1);   // above the main loop (1), same core
}
struct MotionGuard { MotionGuard() { if (motionLock) xSemaphoreTake(motionLock, portMAX_DELAY); } ~MotionGuard() { if (motionLock) xSemaphoreGive(motionLock); } };

volatile bool touched = false;
// ---------------------------------------------------------------------- web
WebServer server(80);
String stateJson() {
  String s = "{\"name\":\"" ROBOT_NAME "\",\"mode\":" + String((int)mode) + ",\"mood\":\"" + MOOD_NAMES[mood] + "\"";
  s += ",\"pan\":" + String(pan.target, 1) + ",\"nod\":" + String(nod.target, 1);
  s += ",\"panTrim\":" + String(pan.trimUs) + ",\"nodTrim\":" + String(nod.trimUs);
  s += ",\"panInv\":" + String(pan.inverted ? 1 : 0) + ",\"nodInv\":" + String(nod.inverted ? 1 : 0);
  s += ",\"pair\":\"" + pairCode + "\",\"broker\":\"" + pairBroker + "\",\"link\":" + String(mqtt.connected() ? 1 : 0);
  s += ",\"partnerAgo\":" + String(partnerSeenAt ? (long)((millis() - partnerSeenAt) / 1000) : -1L) + ",\"sending\":" + String(txChunk >= 0 ? 1 : 0);
  s += ",\"arms\":" + String(addons::armsOk ? 1 : 0) + ",\"glow\":" + String(ADDON_GLOW) + ",\"drive\":" + String(addons::driveOk ? ADDON_DRIVE : 0) + ",\"edge\":" + String(addons::edgeMask);
  String lab = cdLabel; lab.replace("\\", ""); lab.replace("\"", ""); { String e; for (unsigned i = 0; i < lab.length(); i++) { uint8_t c = lab[i]; if (c < 32) { char u[8]; snprintf(u, sizeof u, "\\u%04x", c); e += u; } else e += (char)c; } lab = e; }   // JSON: the font's heart and smiley travel as \u0003 / \u0001 and survive a re-save
  s += ",\"tz\":" + String(tzSet ? tzMinAt((long)time(nullptr)) : 0) + ",\"tzs\":\"" + tzRaw + "\",\"timeOk\":" + String(timeOk() ? 1 : 0) + ",\"quietFrom\":" + String(quietFrom) + ",\"quietTo\":" + String(quietTo) + ",\"quiet\":" + String(quietActive ? 1 : 0);
  s += ",\"cdAt\":" + String(cdAt) + ",\"cdDay\":" + String(cdDay) + ",\"cdLabel\":\"" + lab + "\",\"days\":" + String(daysLeft()) + ",\"voice\":" + String(addons::voiceOk ? 1 : 0);
#if BOARD == 3
  s += ",\"faceDrawMs\":" + String(faceDrawMs) + ",\"faceSendMs\":" + String(faceSendMs) + ",\"up\":" + String(millis() / 1000) + ",\"heap\":" + String(ESP.getFreeHeap());
  s += ",\"cloud\":" + String(cloud::online ? 1 : 0) + ",\"cloudJobs\":" + String(cloud::jobs) + ",\"cloudErr\":" + String(cloud::lastError) + ",\"cloudMs\":" + String(cloud::connectMs) + ",\"phone\":" + String(phoneOpen ? 1 : 0);
  s += ",\"menu\":" + String(menuOpen ? 1 : 0) + ",\"taps\":" + String(tapCount) + ",\"tap\":[" + String(tapX) + "," + String(tapY) + "],\"tapRaw\":[" + String(tapRawX) + "," + String(tapRawY) + "],\"touchMap\":" + String(touchMap);
  s += ",\"unitRev\":" + String(unitRev) + ",\"touch\":" + String(touchAddr ? 1 : 0);
#endif
  s += ",\"w\":" + String(SCREEN_W) + ",\"h\":" + String(SCREEN_H) + ",\"mono\":" + String(SCREEN_MONO) + ",\"nodUp\":" + String((int)NOD_LIMIT_UP_DEG) + ",\"nodDown\":" + String((int)NOD_LIMIT_DOWN_DEG) +
#if BOARD == 3
       ",\"album\":" + String(album::count) + ",\"albumAt\":" + String(album::at + 1) + ",\"albumMs\":" + String(album::decodeMs) +
#endif
       ",\"idle\":" + String(idleMotion ? 1 : 0) + ",\"hasImage\":" + String(imgFill >= IMG_BYTES ? 1 : 0) + ",\"drawMs\":" + String(lpAvgShown) + ",\"drawMaxMs\":" + String(lpMaxShown) + ",\"stepMs\":" + String(stAvgShown) + ",\"stepMaxMs\":" + String(stMaxShown) + "}";
  return s;
}
#if BOARD == 3
void uiEvent(touchui::Event e, int x, int y) {        // what a finger does
  using namespace touchui;
  if (e == NONE) return;
  tapCount++; lastCommand = menuAt = millis();
  if (!faceOk) { if (e == TAP || e == HOLD) touched = true; return; }
  if (phoneOpen) {
    if (e == HOLD) { cloud::renew = true; phoneShow(); } else phoneClose();
    return;
  }
  if (menuOpen) {
    if (menu.picked >= 0) return;                     // one was just chosen
    Hit h = e == TAP ? menu.tap(x, y) : menu.swipe(e);
    if (h == H_SURPRISE) { menu.picked = random(GALLERY_COUNT); menu.tab = menu.picked >= menu.acts; int p = menu.tab ? menu.picked - menu.acts : (menu.picked - 13 + menu.acts) % menu.acts; menu.page = p / PER; }
    if (h == H_PHONE) { menuClose(); phoneShow(); return; }
    if (h == H_PHOTOS) { menuClose(); if (mode != MODE_ALBUM) albumShow(); return; }
    if (h == H_CLOSE) menuClose(); else if (h != H_NOTHING) menuDirty = true;
    return;
  }
  if (e == HOLD) { touched = true; return; }          // petting: hearts
  if (mode == MODE_ALBUM && (e == TAP || e == SWIPE_LEFT || e == SWIPE_RIGHT)) { album::turn(e == SWIPE_RIGHT ? -1 : 1); dirty = true; return; }   // swipe up or down: the menu
  if (e != TAP) { menuShow(); return; }
  if (mode != MODE_EYES) { mode = MODE_EYES; saveState(); faceWait(); vocat::invalidate(); return; }   // a picture or a text: back to the eyes
  static const char *const NICE[] = {"Wink", "Laugh", "Surprised", "Shy", "Glee", "Cheeky", "Crosseyed", "Starstruck", "Exclaim"}, *const CROSS[] = {"Annoyed", "Dizzy", "Angry"};
  static uint32_t since = 0; static int quick = 0, last = -1;
  uint32_t now = millis(); quick = now - since < 1500 ? quick + 1 : 0; since = now;
  if (quick >= 4) { vocat::show(CROSS[(quick - 4) % 3]); }                                            // poked again and again
  else { int k; do k = random(9); while (k == last); last = k; vocat::show(NICE[k]); }
  vocat::lookAt((x - SCREEN_W / 2) / (SCREEN_W / 2.0f), (y - SCREEN_H / 2) / (SCREEN_H / 2.0f));      // and it looks at the finger
}
#endif
void ok() {
#if BOARD == 3
  menuClose();                                        // the phone changed something: show it
#endif
  lastCommand = millis(); server.send(200, "application/json", stateJson()); }
void handleUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) { stageFill = 0; imgFile = FSYS.open("/face.tmp", "w"); }
  else if (up.status == UPLOAD_FILE_WRITE) {
    if (!imgStage) return;                     // no memory for a picture (should not happen: 8 MB fitted)
    size_t n = min((size_t)up.currentSize, IMG_BYTES - stageFill);
    memcpy((uint8_t *)imgStage + stageFill, up.buf, n); stageFill += n;
    if (imgFile) imgFile.write(up.buf, n);
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) { if (imgFile) imgFile.close(); }
}
void handlePartnerUpload() {
  HTTPUpload &up = server.upload();
  if (txChunk >= 0) return;                      // a picture is still being sent: leave it alone (the request is refused below)
  if (up.status == UPLOAD_FILE_START) { txFill = 0; txGot = true; }
  else if (up.status == UPLOAD_FILE_WRITE && txImg) {
    size_t n = min((size_t)up.currentSize, pairlink::RIMG_BYTES - txFill);
    memcpy(txImg + txFill, up.buf, n); txFill += n;
  }
}
void partnerReply(bool sent) {
  lastCommand = millis();
  server.send(sent ? 200 : 503, "application/json", sent ? stateJson() : "{\"error\":\"not linked to the other robot\"}");
}
void setupWeb() {
  // ---- things sent to the OTHER robot through the pair link
  server.on("/api/partner/poke", HTTP_POST, []() { partnerReply(pairSend(pairlink::POKE)); });
  server.on("/api/partner/text", HTTP_POST, []() { String r = server.arg("t"); r.trim(); if (!r.length()) { server.send(400, "application/json", "{\"error\":\"nothing to send\"}"); return; }
    String t = plain(r, 160); if (!t.length()) { server.send(400, "application/json", "{\"error\":\"The screen cannot show those symbols\"}"); return; }
    partnerReply(pairSend(pairlink::TEXT, t.c_str())); });   // cleaned first: 160 characters, not 160 bytes of emoji
  server.on("/api/partner/mood", HTTP_POST, []() { partnerReply(pairSend(pairlink::MOOD, server.arg("m").c_str())); });
  server.on("/api/partner/gesture", HTTP_POST, []() { partnerReply(pairSend(pairlink::GESTURE, server.arg("g").c_str())); });
  server.on("/api/partner/move", HTTP_POST, []() { String b = String(server.arg("pan").toFloat(), 1) + "," + String(server.arg("nod").toFloat(), 1); partnerReply(pairSend(pairlink::MOVE, b.c_str())); });
  server.on("/api/countdown", HTTP_POST, []() {
    long long at = atoll(server.arg("at").c_str());
    if (at < 0 || at >= 2145916800LL) { server.send(400, "application/json", "{\"error\":\"Pick a date before 2038\"}"); return; }   // the robot's clock ends in Jan 2038
    long day = server.hasArg("day") ? atol(server.arg("day").c_str()) : -1;      // the phone's chosen calendar date, days since 1970
    if (day <= 0 || day >= 24837) day = -1;                                      // missing or out of range: work it out from "at"
    if (day > 0 && at > 0 && labs(day - dayOfAt((long)at)) > 1) day = -1;        // a date more than a day from "at" is not believed
    if (at > 0 && timeOk() && daysFor((long)at, day) == DAYS_OVER) { server.send(400, "application/json", "{\"error\":\"That date has passed\"}"); return; }
    cdAt = (long)at; cdDay = day; cdLabel = plain(server.arg("label"), 24);
    prefs.putLong("cdAt", cdAt); prefs.putLong("cdDay", cdDay); prefs.putString("cdLabel", cdLabel);
    if (cdAt > 0) { mode = MODE_COUNT; dirty = true; saveState(); }
    ok();
  });
  server.on("/api/partner/image", HTTP_POST, []() {
    bool good = txGot && txImg && txFill >= pairlink::RIMG_BYTES && mqtt.connected() && txChunk < 0;
    txGot = false;
    if (good) { txTransfer++; txChunk = 0; } else if (txChunk < 0) txFill = 0;   // refused: nothing is left over to send later
    partnerReply(good);
  }, handlePartnerUpload);
  server.on("/api/pair", HTTP_POST, []() {             // check everything first, then store: a refused request changes nothing
    String code = server.arg("code"); code.toLowerCase(); code.trim();
    if (code.length() && !pairlink::validCode(code.c_str())) { server.send(400, "application/json", "{\"error\":\"code: 8-24 letters, digits or dashes\"}"); return; }
    String b = server.hasArg("broker") ? server.arg("broker") : String(""); char h[64] = {0};
    if (b.length() && (b.length() >= 64 || textclean::hostOnly(b.c_str(), h, sizeof h) != b.length())) { server.send(400, "application/json", "{\"error\":\"broker: a host name only (letters, digits, dots, dashes)\"}"); return; }
    pairCode = code; prefs.putString("pair", pairCode);
    if (b.length()) { pairBroker = h; prefs.putString("broker", pairBroker); }
    pairConfigure(); ok();
  });
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", PAGE_HTML); });
  server.on("/api/state", HTTP_GET, []() { server.send(200, "application/json", stateJson()); });
  server.on("/api/image", HTTP_POST, []() {
    bool good = imgStage && imgBuf && stageFill >= IMG_BYTES;
    if (good) { memcpy(imgBuf, imgStage, IMG_BYTES); imgFill = IMG_BYTES; FSYS.remove("/face.raw"); if (!FSYS.rename("/face.tmp", "/face.raw")) { File f = FSYS.open("/face.raw", "w"); if (f) { f.write((uint8_t *)imgBuf, IMG_BYTES); f.close(); } FSYS.remove("/face.tmp"); } mode = MODE_IMAGE; dirty = true; saveState(); }
    else FSYS.remove("/face.tmp");               // refused: the picture shown and saved before stays
    stageFill = 0;                               // a later request with no file must not re-apply this one
    lastCommand = millis();
    server.send(good ? 200 : 400, "application/json", good ? stateJson() : "{\"error\":\"picture has the wrong size for this screen\"}");
  }, handleUpload);
  server.on("/api/mode", HTTP_POST, []() {
    String m = server.arg("m");
#if BOARD == 3
    if (m == "album") { albumShow(); ok(); return; }
#endif
    if (m == "eyes") mode = MODE_EYES; else if (m == "image") mode = MODE_IMAGE; else if (m == "text") mode = MODE_TEXT; else if (m == "count") mode = MODE_COUNT;
    dirty = true; saveState(); ok();
  });
  server.on("/api/mood", HTTP_POST, []() {
    setMoodNamed(server.arg("m"));
    if (server.hasArg("color")) eyeColor = (uint16_t)strtoul(server.arg("color").c_str(), nullptr, 16);
    moodUntil = 0; mode = MODE_EYES; saveState(); ok();
  });
#if BOARD == 3
  server.on("/api/album", HTTP_POST, []() {            // ?n=1 with a JPEG: save it as photo 1; ?clear=1: remove them all
    const char *bad = nullptr;
    if (server.arg("clear") == "1") album::clearAll(); else bad = album::uploadSave(server.arg("n").toInt());
    lastCommand = millis(); if (mode == MODE_ALBUM) dirty = true;
    server.send(bad ? 400 : 200, "application/json", bad ? String("{\"error\":\"") + bad + "\"}" : stateJson());
  }, []() {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) album::uploadStart();
    else if (up.status == UPLOAD_FILE_WRITE) album::uploadSome(up.buf, up.currentSize);
    else if (up.status == UPLOAD_FILE_ABORTED) { album::rawLen = 0; album::tooBig = true; }
  });
  server.on("/api/shows", HTTP_GET, []() {             // names for the page's list
    String s = "{\"acts\":["; for (int i = 0; i < vocat::actCount(); i++) s += String(i ? ",\"" : "\"") + vocat::actName(i) + "\"";
    s += "],\"faces\":["; for (int i = 0; i < vocat::faceCount(); i++) s += String(i ? ",\"" : "\"") + vocat::faceName(i) + "\"";
    server.send(200, "application/json", s + "],\"cols\":" + String(GALLERY_COLS) + ",\"pics\":" + String(GALLERY_COUNT) + ",\"tag\":\"" GALLERY_TAG "\"}");
  });
  server.on("/gallery.webp", HTTP_GET, []() {          // the address changes with the pictures, so a phone fetches them once
    server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    server.send_P(200, "image/webp", (PGM_P)GALLERY_WEBP, sizeof(GALLERY_WEBP));
  });
  server.on("/api/tap", HTTP_POST, []() {             // a finger from far away, for tests; m = how the touch chip is turned (0-7), kept
    if (server.hasArg("m")) { touchMap = server.arg("m").toInt() & 7; prefs.putUChar("touchMap", touchMap); }
    String g = server.arg("g");
    touchui::Event e = g == "hold" ? touchui::HOLD : g == "left" ? touchui::SWIPE_LEFT : g == "right" ? touchui::SWIPE_RIGHT : g == "up" ? touchui::SWIPE_UP : g == "down" ? touchui::SWIPE_DOWN : server.hasArg("x") ? touchui::TAP : touchui::NONE;
    uiEvent(e, constrain((int)server.arg("x").toInt(), 0, SCREEN_W - 1), constrain((int)server.arg("y").toInt(), 0, SCREEN_H - 1));
    server.send(200, "application/json", stateJson());
  });
  server.on("/api/show", HTTP_POST, []() {
    if (!faceOk || !vocat::show(server.arg("n").c_str())) { server.send(400, "application/json", "{\"error\":\"No such animation\"}"); return; }
    if (mode != MODE_EYES) { mode = MODE_EYES; saveState(); }
    ok();
  });
#endif
  server.on("/api/text", HTTP_POST, []() {
    String r = server.arg("t"); r.trim();
    if (!r.length()) { server.send(400, "application/json", "{\"error\":\"Type something first\"}"); return; }   // empty or spaces: keep what is shown
    String m = plain(r, 160);
    if (!m.length()) { server.send(400, "application/json", "{\"error\":\"The screen cannot show those symbols\"}"); return; }   // emoji or invisible only: keep what is shown
    message = m;
    mode = MODE_TEXT; dirty = true; saveState(); ok(); });
  server.on("/api/move", HTTP_POST, []() {
    gSteps = nullptr;
    if (server.hasArg("pan")) setTarget(pan, server.arg("pan").toFloat());
    if (server.hasArg("nod")) setTarget(nod, server.arg("nod").toFloat());
    ok();
  });
  server.on("/api/gesture", HTTP_POST, []() {
    playNamed(server.arg("g"));
    ok();
  });
  server.on("/api/arms", HTTP_POST, []() { addons::armsPlay(server.arg("g")); ok(); });
  server.on("/api/glow", HTTP_POST, []() {
    addons::glowColor = strtoul(server.arg("c").c_str(), nullptr, 16) & 0xFFFFFF; prefs.putUInt("glow", addons::glowColor); ok();
  });
  server.on("/api/drive", HTTP_POST, []() {
    addons::driveCommand(server.arg("x").toFloat(), server.arg("f").toFloat(), server.arg("w").toFloat());
    server.send(200, "application/json", "{\"edge\":" + String(addons::edgeMask) + "}");
  });
  server.on("/api/config", HTTP_POST, []() {
    if (server.hasArg("panTrim")) { { MotionGuard g; pan.trimUs = constrain(server.arg("panTrim").toInt(), -TRIM_MAX_US, TRIM_MAX_US); pan.driving = true; pan.arrivedAt = 0; } prefs.putInt("panTrim", pan.trimUs); }
    if (server.hasArg("nodTrim")) { { MotionGuard g; nod.trimUs = constrain(server.arg("nodTrim").toInt(), -TRIM_MAX_US, TRIM_MAX_US); nod.driving = true; nod.arrivedAt = 0; } prefs.putInt("nodTrim", nod.trimUs); }
    if (server.hasArg("tz")) { tzMin = constrain(server.arg("tz").toInt(), -840, 840); prefs.putInt("tz", tzMin); tzSet = true;
      tzParse(server.arg("tzs")); prefs.putString("tzs", tzRaw); }
    if (server.hasArg("quietFrom")) { quietFrom = constrain(server.arg("quietFrom").toInt(), -1, 1439); quietTo = constrain(server.arg("quietTo").toInt(), -1, 1439); prefs.putInt("qFrom", quietFrom); prefs.putInt("qTo", quietTo); }
    if (server.hasArg("panInv")) { bool v = server.arg("panInv") == "1"; if (v != pan.inverted) { MotionGuard g; setInverted(pan, v); } prefs.putBool("panInv", pan.inverted); }
    if (server.hasArg("nodInv")) { bool v = server.arg("nodInv") == "1"; if (v != nod.inverted) { MotionGuard g; setInverted(nod, v); } prefs.putBool("nodInv", nod.inverted); }
    if (server.hasArg("idle")) { idleMotion = server.arg("idle") == "1"; saveState(); }
    ok();
  });
}

// -------------------------------------------------------------------- touch
void IRAM_ATTR onTouch() { touched = true; }
#if BOARD == 1
uint32_t touchBase = 0;
void touchPoll() {                     // capacitive touch wire: the reading rises when a finger is on it
#if TOUCH_PIN >= 0
  static uint8_t hits = 0; static uint32_t last = 0;
  if (millis() - last < 60) return;
  last = millis();
  uint32_t v = touchRead(TOUCH_PIN);
  if (!touchBase) { touchBase = v; return; }
  if (v > touchBase + touchBase / 4) { if (++hits == 3) touched = true; } else { hits = 0; touchBase = (touchBase * 15 + v) / 16; }
#endif
}
void chime(int a, int b, int c) {      // three short notes: on the speaker if fitted, else the buzzer. Silent in quiet hours.
  if (quietActive) return;
#if ADDON_VOICE
  addons::voiceChime(a, b, c);
#elif BUZZER_PIN >= 0
  int f[3] = {a, b, c};
  for (int i = 0; i < 3; i++) { ledcWriteTone(4, f[i]); delay(110); }
  ledcWriteTone(4, 0);
#endif
}
#elif BOARD == 2 || BOARD == 3
static bool i2cAck(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }
static void expanderWrite(uint8_t reg, uint8_t v) { Wire.beginTransmission(EXPANDER_ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
#if BOARD == 3
void touchPoll() {                     // where the finger is. The V2 touch chip sleeps (no answer) when untouched.
  static uint32_t last = 0; static touchui::Tracker tr; static int x = 0, y = 0;
  if (!touchAddr || millis() - last < 20) return;
  last = millis();
  bool now = false; Wire.beginTransmission(touchAddr); Wire.write(0x02);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom((int)touchAddr, 5) == 5) {
    uint8_t b[5]; for (int i = 0; i < 5; i++) b[i] = Wire.read();
    uint8_t n = b[0] & 0x0F; now = n >= 1 && n <= 2;
    if (now) { tapRawX = (b[1] & 0x0F) << 8 | b[2]; tapRawY = (b[3] & 0x0F) << 8 | b[4]; touchui::toScreen(tapRawX, tapRawY, touchMap, SCREEN_W, SCREEN_H, x, y); }
  }
  touchui::Event e = tr.feed(now, x, y, last);
  if (e != touchui::NONE) { tapX = tr.x0; tapY = tr.y0; uiEvent(e, tr.x0, tr.y0); }
}
#else
void touchPoll() {                     // a finger anywhere on the glass pets the robot. The V2 touch chip sleeps (no answer) when untouched.
  static uint32_t last = 0; static bool down = false;
  if (!touchAddr || millis() - last < 50) return;
  last = millis();
  Wire.beginTransmission(touchAddr); Wire.write(0x02);
  bool now = false;
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom((int)touchAddr, 1) == 1) { uint8_t n = Wire.read() & 0x0F; now = n >= 1 && n <= 2; }
  if (now && !down) touched = true;
  down = now;
}
#endif
#if BOARD == 3
// The 2.41-inch unit exists in two board versions that wire the resets differently (maker's circuit drawings: 2025 and "V2.0", June 2026):
//   V2: screen reset = expander pin 0 with a 10 k pull-DOWN (the screen stays in reset until that pin is driven high),
//       touch reset = expander pin 1 (10 k pull-up), GPIO21 = the screen's sync OUTPUT (4.7 k pull-up).
//   V1: screen reset = GPIO21 (no resistor on it), expander pin 0 = the screen's sync output (or not connected),
//       expander pin 1 = the screen's power enable (10 k pull-up).
// Until the version is known, lines are only ever pulled LOW; nothing is driven high onto a line another chip may be driving.
// Two independent tests, made with every expander pin an input (on V2 the pull-down then holds the screen in reset, so its sync output is quiet):
//   A. GPIO21 read with the chip's weak pull-down and then its weak pull-up. V1: nothing else is on the line, so it follows (0 then 1).
//      V2: the board's 4.7 k pull-up or the screen's output decides, so both readings are the same.
//   B. Expander pin 1 held low: a V2 touch chip is in reset and does not answer on the I2C bus; a V1 touch chip still answers.
// If the two tests disagree, or neither gives an answer, the version is "unknown" and nothing is driven high.
static uint8_t probe21() {             // 1 = follows the weak pulls (V1), 2 = held by something else (V2), 0 = unsteady
  uint8_t lo = 0, hi = 0;
  for (int i = 0; i < 3; i++) {
    pinMode(21, INPUT_PULLDOWN); delay(2); lo += digitalRead(21);
    pinMode(21, INPUT_PULLUP); delay(2); hi += digitalRead(21);
  }
  pinMode(21, INPUT);
  if (lo == 0 && hi == 3) return 1;
  if ((lo == 0 && hi == 0) || (lo == 3 && hi == 3)) return 2;
  return 0;
}
static void screenResets() {
  bool exp = false; for (int i = 0; i < 3 && !exp; i++) { exp = i2cAck(EXPANDER_ADDR); if (!exp) delay(10); }   // asked up to three times
  if (exp) expanderWrite(0x03, 0xFF);  // first of all: every expander pin an input, whatever an earlier program left it driving.
                                       // On V2 the 10 k pull-down now holds the screen in reset, so its sync output is quiet.
  bool touchUp = false;                // wait until the touch chip has answered once with nothing held: after power-on it needs a few hundred ms
  for (int i = 0; i < 100 && !touchUp; i++) { touchUp = i2cAck(0x38); if (!touchUp) delay(10); }
  uint8_t a = probe21(), b = 0;        // test A
  bool ackAfter = touchUp;
  if (exp && touchUp) {                // test B needs a touch chip that was answering
    expanderWrite(0x01, 0xFD);         // latch: pin 1 will be low once it is an output
    expanderWrite(0x03, 0xFD);         // pin 1 low
    delay(10);
    bool ackHeld = false; for (int i = 0; i < 3; i++) { if (i2cAck(0x38)) ackHeld = true; delay(3); }   // asked three times
    expanderWrite(0x03, 0xFF);         // let pin 1 go (its pull-up raises it)
    ackAfter = ackHeld;
    for (int i = 0; i < 100 && !ackAfter; i++) { delay(10); ackAfter = i2cAck(0x38); }   // out of reset it needs a few hundred ms again: wait up to 1 s
    b = ackHeld ? 1 : (ackAfter ? 2 : 0);
  }
  unitRev = (a && b && a != b) ? 0 : (b ? b : a);
  if (unitRev == 2 && !exp) unitRev = 0;   // a V2 without its expander cannot be started
  if (unitRev == 2) {                  // V2: release the screen's reset by driving expander pin 0 high and keeping it there
    expanderWrite(0x01, 0xFF);
    expanderWrite(0x03, 0xFE);
  } else if (unitRev == 1) {           // V1: reset pulse on GPIO21, then held high
    digitalWrite(21, LOW); pinMode(21, OUTPUT); delay(20); digitalWrite(21, HIGH);
  } else {
    pinMode(21, INPUT_PULLUP);         // unknown: only the weak pull-up, so a V1 reset line does not float and a V2 sync output is not fought
  }
  delay(120);
  if (!ackAfter) touchAddr = 0;        // no touch chip answering: do not poll it
}
#endif
#if BOARD == 3 && !ADDON_VOICE
void chime(int a, int b, int c) {      // optional piezo on BUZZER_PIN
  if (quietActive) return;
  int f[3] = {a, b, c};
  for (int i = 0; i < 3; i++) { ledcWriteTone(4, f[i]); delay(110); }
  ledcWriteTone(4, 0);
}
#else
void chime(int a, int b, int c) { if (!quietActive) addons::voiceChime(a, b, c); }
#endif
#else
void touchPoll() {}
void chime(int a, int b, int c) { if (!quietActive) addons::voiceChime(a, b, c); }
#endif

// --------------------------------------------------------------------- WiFi
// Runs by itself on the other processor core, so a missing or slow network never holds up the face. It joins the saved WiFi and keeps
// trying. If that fails during the first minutes after power-on, it also opens "Deskbot-Setup", where a phone can pick another WiFi.
// That network is open to anybody nearby, so it is only offered for SETUP_WINDOW after power-on: to change the WiFi later, unplug the
// robot and plug it in again. Both the robot's page and the setup page need port 80, so the page is closed while the setup is open.
volatile bool wifiPretendOff = false;                // for tests: no network until the next restart
volatile bool webWanted = false, webRunning = false, setupOpen = false;
static const uint32_t SETUP_WINDOW = 10 * 60000UL, SETUP_AFTER = 30000, RETRY = 20000;
void wifiTask(void *) {
  static WiFiManager wm;
  wm.setDebugOutput(false); wm.setHostname(ROBOT_NAME); wm.setConfigPortalBlocking(false); wm.setConfigPortalTimeout(300); wm.setConnectTimeout(15);
  // the setup pages must not let a stranger load other software, wipe the saved WiFi or restart the robot. This callback runs before the
  // library adds its own pages, and the web server answers with the first page that matches, so these refusals win.
  static std::vector<const char *> wmMenu = {"wifi", "exit"};
  wm.setMenu(wmMenu);
  wm.setWebServerCallback([]() {
    for (const char *u : {"/update", "/u", "/erase", "/restart"})
      wm.server->on(u, HTTP_ANY, []() { wm.server->send(403, "text/plain", "Not available on this robot"); });
  });
  bool saved = wm.getWiFiIsSaved(), known = false; uint32_t tried = millis(), downSince = tried;
  auto join = []() { if (!wifiPretendOff) WiFi.begin(); };
  if (saved) join();
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(20));
    uint32_t now = millis(); bool up = WiFi.status() == WL_CONNECTED;
    if (wifiPretendOff && up) { WiFi.disconnect(); up = false; }
    if (setupOpen) {
      wm.process(); up = WiFi.status() == WL_CONNECTED;
      if (up && wm.getConfigPortalActive()) wm.stopConfigPortal();
      if (!wm.getConfigPortalActive()) { setupOpen = false; saved = wm.getWiFiIsSaved(); tried = downSince = millis(); if (!up && saved) join(); }
      else if (!up && saved && WiFi.softAPgetStationNum() == 0 && now - tried > 60000) { tried = now; join(); }   // the router may be back; not while somebody uses the setup
      continue;
    }
    if (up) {
      downSince = tried = now;
      if (!known) { known = true; MDNS.begin(ROBOT_NAME); MDNS.addService("http", "tcp", 80); configTime(0, 0, NTP_SERVER); }   // clock in UTC; the phone supplies the time zone
      webWanted = true; continue;
    }
    if (saved && now - tried > RETRY) { tried = now; WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(100)); join(); }
    if (now < SETUP_WINDOW && now - downSince > (saved ? SETUP_AFTER : 0)) {
      webWanted = false; while (webRunning) vTaskDelay(pdMS_TO_TICKS(20));
      wm.startConfigPortal(SETUP_AP_NAME); setupOpen = true; tried = millis();
    }
  }
}
// Over the USB cable: '?' = one line of status, 'e' = show the eyes, 'p' = connect a phone, 'x' = act as if there were no WiFi until the next restart. It only ever answers, because with nobody listening a print would wait.
void usbCommands() {
  while (Serial.available()) {
    int c = Serial.read();
    if (c == 'e' && mode != MODE_EYES) { mode = MODE_EYES; dirty = true; saveState(); }
    if (c == 'x') wifiPretendOff = true;
#if BOARD == 3
    if (c == 'p') { menuClose(); phoneShow(); Serial.println(String("code ") + cloud::code); }
#endif
    if (c == '?') { Serial.printf("up %lu s, wifi %d, setup %d, page %d\n", (unsigned long)(millis() / 1000), WiFi.status() == WL_CONNECTED, setupOpen, webRunning); Serial.println(stateJson()); }
  }
}

// -------------------------------------------------------------------- setup
#if BOARD == 3
SET_LOOP_TASK_STACK_SIZE(16 * 1024);               // drawing the animated face needs more than the usual 8 KB
#endif
void setup() {
  Serial.begin(115200);
  imgBuf = (uint16_t *)bigAlloc(IMG_BYTES); imgStage = (uint16_t *)bigAlloc(IMG_BYTES);
#if BOARD == 1
  Wire.begin(I2C_SDA, I2C_SCL, 100000); addons::wireUp = true;   // slow bus: the screen's wires run beside the servo leads
  gfx->begin();
#if BUZZER_PIN >= 0
  ledcSetup(4, 2000, 8); ledcAttachPin(BUZZER_PIN, 4); ledcWriteTone(4, 0);
#endif
#elif BOARD == 3
  Wire.begin(I2C_SDA, I2C_SCL, 400000); addons::wireUp = true;
  screenResets();                      // works out which board version this is and resets screen and touch the way that version needs
  gfx->begin(40000000);                // 40 MHz, as in the maker's examples (this display library's own default is 80 MHz)
  screenBright(200);
  ledcSetup(4, 2000, 8); ledcAttachPin(BUZZER_PIN, 4); ledcWriteTone(4, 0);
#elif BOARD == 2
  Wire.begin(I2C_SDA, I2C_SCL, 400000); addons::wireUp = true;
  expanderWrite(0x03, 0xF8); expanderWrite(0x01, 0x00); delay(20); expanderWrite(0x01, 0x07); delay(120);   // pins 0..2 as outputs: low, then high (releases the resets)
  touchAddr = 0x15; for (int i = 0; i < 10 && touchAddr != 0x38; i++) { if (i2cAck(0x38)) touchAddr = 0x38; else delay(50); }   // the first version's touch chip can take a while to wake: ask for half a second
  { int kind = AMOLED_PANEL ? AMOLED_PANEL : (touchAddr == 0x38 ? 1 : 2);
    if (kind == 1) panel = panelV1 = new Arduino_SH8601(bus, GFX_NOT_DEFINED, 0, 368, 448);
    else panel = panelV2 = new Arduino_CO5300(bus, GFX_NOT_DEFINED, 0, false, 368, 448, 16, 0, 0, 0); }   // argument order of display library 1.4.9
  gfx = new Arduino_Canvas(SCREEN_H, SCREEN_W, panel, 0, 0, AMOLED_FLIP ? 3 : 1);   // the frame is kept upright (368 x 448) and drawn into sideways
  gfx->begin(40000000);                // 40 MHz, as in the maker's examples (this display library's own default is 80 MHz)
  screenBright(200);
#else
  pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, LOW);
  gfx->begin(40000000);
  digitalWrite(LCD_BL, HIGH);
#endif
  FSYS.begin(true);
  prefs.begin("deskbot", false);
  
#if BOARD == 3
  touchMap = prefs.getUChar("touchMap", touchMap) & 7;
#endif
  loadModeMood();
  message = plain(prefs.getString("msg", "hi!"), 160); eyeColor = prefs.getUShort("eye", 0x07FF); idleMotion = prefs.getBool("idle", true);
  pan.trimUs = constrain(prefs.getInt("panTrim", 0), -TRIM_MAX_US, TRIM_MAX_US); nod.trimUs = constrain(prefs.getInt("nodTrim", 0), -TRIM_MAX_US, TRIM_MAX_US);
  pan.inverted = prefs.getBool("panInv", false); nod.inverted = prefs.getBool("nodInv", false);
  tzMin = prefs.getInt("tz", 0); tzSet = prefs.isKey("tz"); tzParse(prefs.getString("tzs", "")); quietFrom = prefs.getInt("qFrom", -1); quietTo = prefs.getInt("qTo", -1);
  cdAt = prefs.getLong("cdAt", 0); cdDay = prefs.getLong("cdDay", -1); cdLabel = plain(prefs.getString("cdLabel", ""), 24);
  if (imgBuf) loadImageFromFlash();
#if BOARD == 3
  album::recount(); if (album::count) album::at = random(album::count);
#endif
  txImg = (uint8_t *)bigAlloc(pairlink::RIMG_BYTES); pairRx.img = (uint8_t *)bigAlloc(pairlink::RIMG_BYTES);
  pairCode = prefs.getString("pair", ""); if (pairCode.length() && !pairlink::validCode(pairCode.c_str())) pairCode = ""; pairBroker = prefs.getString("broker", PAIR_BROKER); { char h[64]; if (!textclean::hostOnly(pairBroker.c_str(), h, sizeof h) || pairBroker.length() >= 64 || strlen(h) != pairBroker.length()) pairBroker = PAIR_BROKER; }

  // servos: go to centre gently, one at a time, so the supply never sees both start together
  pwmAttach(nod); pwmWriteUs(nod, angleToUs(nod, 0)); nod.driving = true; delay(400);
  pwmAttach(pan); pwmWriteUs(pan, angleToUs(pan, 0)); pan.driving = true;

  addons::armsSetup(); addons::glowSetup(prefs.getUInt("glow", 0xFF9040)); addons::driveSetup(); addons::voiceSetup();
#if BOARD == 0
  pinMode(TP_RST, OUTPUT); digitalWrite(TP_RST, LOW); delay(10); digitalWrite(TP_RST, HIGH);
  pinMode(TP_INT, INPUT_PULLUP); attachInterrupt(digitalPinToInterrupt(TP_INT), onTouch, FALLING);
#endif

  // Nothing below waits for a network: the face, the touch screen and the head work the moment the robot has power.
  WiFi.setHostname(ROBOT_NAME); WiFi.mode(WIFI_STA);   // also starts the network code the servers below rely on
#if BOARD == 3
  faceOk = faceBegin();                              // false = no memory: the old eyes are used
#endif
  setupWeb();
  uint8_t mac[6]; WiFi.macAddress(mac);
  selfId = ((uint32_t)mac[2] << 24) | ((uint32_t)mac[3] << 16) | ((uint32_t)mac[4] << 8) | mac[5]; pairRx.self = selfId;
  pairNet.setInsecure();              // encrypted, but the broker's identity is not checked (public broker)
  pairNet.setTimeout(4);
  mqtt.setBufferSize(pairlink::MAX_PACKET + 96); mqtt.setCallback(onPairMessage); mqtt.setSocketTimeout(4);
  pairConfigure();
  lastStep = millis(); startMotionTask();
  xTaskCreatePinnedToCore(wifiTask, "wifi-setup", 10240, nullptr, 1, nullptr, 0);
#if BOARD == 3
  cloud::pageUp = &webRunning; xTaskCreatePinnedToCore(cloud::task, "cloud", 12288, nullptr, 0, nullptr, 0);   // priority 0: its seconds of arithmetic only use spare time, and the watchdog's idle task still gets its turn
#endif
  dirty = true;
  PLAY(G_HELLO); chime(1047, 1319, 1568);
}

void loop() {
  if (webWanted != webRunning) { if (webWanted) server.begin(); else server.stop(); webRunning = webWanted; }
  if (webRunning) server.handleClient();
  usbCommands();
  pairLoop();
  uint32_t now = millis();
  runGesture(); idleLife();                       // these only set targets; the head itself moves in motionTask
  if (now - lastStep >= 20) {                     // the optional arms
    float dt = (now - lastStep) / 1000.0f; lastStep = now;
    addons::armsLoop(dt);
  }
  static uint32_t lastDrive = 0;
  if (now - lastDrive >= 50) {                    // 20 Hz wheels + edge sensors
    lastDrive = now;
    if (addons::driveLoop()) { static uint32_t lastScare = 0; if (now - lastScare > 3000) { lastScare = now; react(SURPRISED, 1500); } }
  }
  if (orbitStep(now) && (mode == MODE_TEXT || mode == MODE_COUNT || (mode == MODE_IMAGE && imgFill < IMG_BYTES))) dirty = true;
  static uint32_t lastClock = 0;
  if (now - lastClock >= 5000) {                  // quiet hours and the countdown follow the clock
    lastClock = now;
    bool q = quietAt(localMinutes(), quietFrom, quietTo);
    if (q && !quietActive) { gSteps = nullptr; setTarget(pan, 0); setTarget(nod, -NOD_LIMIT_DOWN_DEG * 0.6f); }   // settle, head a little down
    if (!q && quietActive) { setTarget(nod, 0); }
    if (q != quietActive) dirty = true;
#if BOARD == 2 || BOARD == 3
#if BOARD == 3
    faceWait();
#endif
    if (q != quietActive) screenBright(q ? SCREEN_DIM : 200);
#endif
    quietActive = q;
    static long shownDays = -100; long d = daysLeft(); if (mode == MODE_COUNT && d != shownDays) { shownDays = d; dirty = true; }
    if (mode == MODE_COUNT && d == DAYS_OVER) { mode = MODE_EYES; dirty = true; saveState(); }   // the day after: back to the eyes
  }
#if BOARD == 3
  if (mode == MODE_ALBUM && !menuOpen && !phoneOpen && !quietActive && album::count > 1 && !dirty && now - album::shownAt > album::NEXT_MS) { album::turn(1); dirty = true; }
#endif
  touchPoll();
  if (touched) { touched = false; static uint32_t lastPet = 0; if (now - lastPet > 1500) { lastPet = now; react(LOVE, 4000); PLAY(G_LOVE); addons::armsPlay("hug"); addons::glowPulse(0xFF3070, 4000); lastCommand = now; pairSend(pairlink::POKE); } }
  if (moodUntil && (int32_t)(now - moodUntil) > 0) { moodUntil = 0; loadModeMood(); dirty = true; }
  if (now - lastFrame >= (BOARD == 3 ? 30 : 40)) { lastFrame = now; uint32_t t0 = millis();
#if BOARD == 3
    if (phoneOpen) { phoneFrame(); return; }
    if (menuOpen) { menuFrame(); return; }
#endif
    render(); if (mode == MODE_EYES) { durNote(loopT, millis(), millis() - t0); lpAvgShown = loopT.avgShown; lpMaxShown = loopT.maxShown; } addons::glowLoop(); }   // drawMs: one eyes redraw
}
