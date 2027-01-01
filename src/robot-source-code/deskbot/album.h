// Photo album of the 2.41-inch robot: JPEG files kept in the robot's own storage (/ph01.jpg, /ph02.jpg, ...), shown full screen.
// The photos are sent over the home WiFi (POST /api/album?n=1) and are never part of this source code or of the website.
#pragma once
#include <Arduino.h>
#include <FFat.h>
#include "esp32s3/rom/tjpgd.h"          // JPEG reader in the chip's own ROM (plain "baseline" JPEG only)

namespace album {
const int MAX_PHOTOS = 60; const size_t MAX_FILE = 400 * 1024; const uint32_t NEXT_MS = 4000;
static uint8_t *raw = nullptr; static uint16_t *px = nullptr; static uint8_t *work = nullptr;   // file, picture, decoder's scratch space
static size_t rawLen = 0, rawPos = 0; static bool tooBig = false;
static int count = 0, at = 0, loaded = -1; static uint32_t shownAt = 0, decodeMs = 0;

static String path(int i) { char b[16]; snprintf(b, sizeof b, "/ph%02d.jpg", i + 1); return String(b); }
static bool memory() {
  if (!raw) raw = (uint8_t *)ps_malloc(MAX_FILE);
  if (!px) px = (uint16_t *)ps_malloc((size_t)SCREEN_W * SCREEN_H * 2);
  if (!work) work = (uint8_t *)malloc(4096);
  return raw && px && work;
}
static UINT readSome(JDEC *, BYTE *to, UINT n) {             // to == null: skip
  if (n > rawLen - rawPos) n = rawLen - rawPos;
  if (to) memcpy(to, raw + rawPos, n);
  rawPos += n; return n;
}
static UINT putBlock(JDEC *, void *bitmap, JRECT *r) {
  const uint8_t *s = (const uint8_t *)bitmap;
  for (int y = r->top; y <= r->bottom; y++) for (int x = r->left; x <= r->right; x++, s += 3)
    if (x < SCREEN_W && y < SCREEN_H) px[y * SCREEN_W + x] = ((s[0] & 0xF8) << 8) | ((s[1] & 0xFC) << 3) | (s[2] >> 3);
  return 1;
}
static bool decode() {                                       // raw -> px; only a photo of exactly the screen's size is accepted
  JDEC d; rawPos = 0; loaded = -1; uint32_t t = millis();
  if (rawLen < 100 || jd_prepare(&d, readSome, work, 4096, nullptr) != JDR_OK || d.width != SCREEN_W || d.height != SCREEN_H) return false;
  rawPos = 0; if (jd_prepare(&d, readSome, work, 4096, nullptr) != JDR_OK || jd_decomp(&d, putBlock, 0) != JDR_OK) return false;
  decodeMs = millis() - t; return true;
}
static void recount() { count = 0; while (count < MAX_PHOTOS && FFat.exists(path(count))) count++; if (at >= count) at = 0; }
static bool load() {                                         // the photo to show now, into px
  if (!count || !memory()) return false;
  if (loaded == at) return true;
  File f = FFat.open(path(at), "r"); if (!f) return false;
  rawLen = f.size() <= MAX_FILE ? f.read(raw, f.size()) : 0; f.close();
  if (!decode()) return false;
  loaded = at; return true;
}
static void turn(int by) { if (count) at = (at + by + count) % count; shownAt = millis(); }
static void uploadStart() { rawLen = 0; tooBig = !memory(); loaded = -1; }
static void uploadSome(const uint8_t *b, size_t n) { if (tooBig || rawLen + n > MAX_FILE) { tooBig = true; return; } memcpy(raw + rawLen, b, n); rawLen += n; }
// n counts from 1 and may replace a photo or add the next one. Returns what went wrong, or nullptr.
static const char *uploadSave(int n) {
  size_t len = rawLen; const char *bad = nullptr;
  if (n < 1 || n > MAX_PHOTOS || n > count + 1) bad = "send the photos in order, starting at 1";
  else if (tooBig || !decode()) bad = "not a plain JPEG of this screen's size";
  else {
    File f = FFat.open("/ph.tmp", "w"); size_t w = f ? f.write(raw, len) : 0; if (f) f.close();
    if (w != len) { FFat.remove("/ph.tmp"); bad = "no room left"; }
    else { FFat.remove(path(n - 1)); if (!FFat.rename("/ph.tmp", path(n - 1))) bad = "could not save"; }
  }
  rawLen = 0; loaded = -1; recount(); return bad;
}
static void clearAll() { for (int i = MAX_PHOTOS - 1; i >= 0; i--) if (FFat.exists(path(i))) FFat.remove(path(i)); loaded = -1; recount(); }
}  // namespace album
