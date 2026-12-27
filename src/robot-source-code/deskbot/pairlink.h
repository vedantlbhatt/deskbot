#pragma once
// Pair link: the tiny message format two Deskbots use to talk to each other over the internet.
// Pure C++ (no Arduino calls) so it can be unit-tested on a computer: see firmware/test/pairlink_test.cpp
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

namespace pairlink {

static const uint8_t MAGIC = 'D', VERSION = 1;
static const size_t HEADER = 7;              // 'D', version, 4-byte sender id, type
static const size_t TEXT_MAX = 160;
// remote pictures travel at half resolution (140x120 RGB565) and are doubled on arrival
static const int RIMG_W = 140, RIMG_H = 120;
static const size_t RIMG_BYTES = (size_t)RIMG_W * RIMG_H * 2;
static const size_t CHUNK = 2800;
static const uint16_t CHUNKS = (uint16_t)((RIMG_BYTES + CHUNK - 1) / CHUNK);   // 12
static const size_t MAX_PACKET = HEADER + 6 + CHUNK;

enum Type : uint8_t { POKE = 'P', TEXT = 'T', MOOD = 'M', GESTURE = 'G', IMAGE = 'I', HELLO = 'H', MOVE = 'V' };   // MOVE body: "pan,nod" in degrees

inline size_t header(uint8_t *out, uint32_t sender, Type t) {
  out[0] = MAGIC; out[1] = VERSION;
  out[2] = sender >> 24; out[3] = sender >> 16; out[4] = sender >> 8; out[5] = sender; out[6] = (uint8_t)t;
  return HEADER;
}
// poke / hello: no body. text / mood / gesture: body is the string (not NUL terminated)
inline size_t encode(uint8_t *out, size_t cap, uint32_t sender, Type t, const char *body = nullptr) {
  size_t n = body ? strlen(body) : 0;
  if (n > TEXT_MAX) n = TEXT_MAX;
  if (cap < HEADER + n) return 0;
  header(out, sender, t);
  if (n) memcpy(out + HEADER, body, n);
  return HEADER + n;
}
inline size_t encodeChunk(uint8_t *out, size_t cap, uint32_t sender, uint16_t transfer, uint16_t index, const uint8_t *img) {
  if (index >= CHUNKS) return 0;
  size_t off = (size_t)index * CHUNK, n = RIMG_BYTES - off < CHUNK ? RIMG_BYTES - off : CHUNK;
  if (cap < HEADER + 6 + n) return 0;
  header(out, sender, IMAGE);
  uint8_t *p = out + HEADER;
  p[0] = transfer >> 8; p[1] = transfer; p[2] = index >> 8; p[3] = index; p[4] = CHUNKS >> 8; p[5] = CHUNKS & 0xFF;
  memcpy(p + 6, img + off, n);
  return HEADER + 6 + n;
}

struct Receiver {
  uint32_t self = 0;
  uint8_t *img = nullptr;            // RIMG_BYTES, owned by caller
  uint16_t transfer = 0xFFFF; uint32_t got = 0; uint32_t fromId = 0;
  char text[TEXT_MAX + 1] = {0};
  // returns the message type when a complete message arrived, 0 otherwise.
  // For IMAGE it returns IMAGE only once, when the last missing chunk lands.
  uint8_t handle(const uint8_t *p, size_t len) {
    if (len < HEADER || p[0] != MAGIC || p[1] != VERSION) return 0;
    uint32_t sender = ((uint32_t)p[2] << 24) | ((uint32_t)p[3] << 16) | ((uint32_t)p[4] << 8) | p[5];
    if (sender == self) return 0;                       // our own echo
    uint8_t t = p[6]; const uint8_t *b = p + HEADER; size_t n = len - HEADER;
    if (t == POKE || t == HELLO) { fromId = sender; return n == 0 ? t : 0; }
    if (t == TEXT || t == MOOD || t == GESTURE || t == MOVE) {
      if (n > TEXT_MAX) return 0;
      memcpy(text, b, n); text[n] = 0; fromId = sender; return t;
    }
    if (t == IMAGE) {
      if (!img || n < 6) return 0;
      uint16_t tr = ((uint16_t)b[0] << 8) | b[1], idx = ((uint16_t)b[2] << 8) | b[3], cnt = ((uint16_t)b[4] << 8) | b[5];
      if (cnt != CHUNKS || idx >= CHUNKS) return 0;
      size_t off = (size_t)idx * CHUNK, want = RIMG_BYTES - off < CHUNK ? RIMG_BYTES - off : CHUNK;
      if (n - 6 != want) return 0;
      if (tr != transfer || sender != fromId) { transfer = tr; got = 0; fromId = sender; }
      bool had = got & (1u << idx);
      memcpy(img + off, b + 6, want); got |= 1u << idx;
      return (!had && got == (1u << CHUNKS) - 1) ? (uint8_t)IMAGE : 0;
    }
    return 0;
  }
};

// nearest-neighbour 2x upscale of the half-size picture into a full 280x240 frame
inline void upscale2x(const uint16_t *src, uint16_t *dst) {
  for (int y = 0; y < RIMG_H; y++) {
    uint16_t *r0 = dst + (size_t)(2 * y) * (RIMG_W * 2), *r1 = r0 + RIMG_W * 2;
    for (int x = 0; x < RIMG_W; x++) { uint16_t c = src[y * RIMG_W + x]; r0[2 * x] = r0[2 * x + 1] = r1[2 * x] = r1[2 * x + 1] = c; }
  }
}

// nearest-neighbour stretch of the half-size picture into any w x h colour frame, letterboxed (black bars), never reads or writes outside
inline void scaleTo(const uint16_t *src, uint16_t *dst, int w, int h) {
  int dw = (int)((long)h * RIMG_W / RIMG_H), dh = h;                       // fill the height...
  if (dw > w) { dw = w; dh = (int)((long)w * RIMG_H / RIMG_W); }           // ...unless that is too wide: then fill the width
  if (dw < 1 || dh < 1) { for (long i = 0; i < (long)w * h; i++) dst[i] = 0; return; }
  int x0 = (w - dw) / 2, y0 = (h - dh) / 2;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    uint16_t c = 0;
    if (x >= x0 && x < x0 + dw && y >= y0 && y < y0 + dh) c = src[((y - y0) * RIMG_H / dh) * RIMG_W + (x - x0) * RIMG_W / dw];
    dst[(long)y * w + x] = c;
  }
}

// a partner's 140x120 colour picture onto a small one-colour screen: letterboxed, ordered 4x4 dither to pure black/white
inline void toMono(const uint16_t *src, uint16_t *dst, int w, int h) {
  static const uint8_t B[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  int dw = h * RIMG_W / RIMG_H; if (dw > w) dw = w;
  int dh = dw * RIMG_H / RIMG_W, x0 = (w - dw) / 2, y0 = (h - dh) / 2;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    uint16_t out = 0;
    if (x >= x0 && x < x0 + dw && y >= y0 && y < y0 + dh) {
      uint16_t c = src[((y - y0) * RIMG_H / dh) * RIMG_W + (x - x0) * RIMG_W / dw];
      int lum = (((c >> 11) & 31) * 8 * 77 + ((c >> 5) & 63) * 4 * 150 + (c & 31) * 8 * 29) >> 8;   // 0..255
      if (lum > B[(y & 3) * 4 + (x & 3)] * 16 + 8) out = 0xFFFF;
    }
    dst[y * w + x] = out;
  }
}

// "pan,nod" -> two numbers. False if it is not two plain numbers in a sane range.
inline bool parseMove(const char *s, float &pan, float &nod) {
  char *e = nullptr; double a = strtod(s, &e);
  if (e == s || *e != ',') return false;
  const char *s2 = e + 1; double b = strtod(s2, &e);
  if (e == s2 || *e != 0) return false;
  if (!(a >= -180 && a <= 180 && b >= -90 && b <= 90)) return false;
  pan = (float)a; nod = (float)b; return true;
}

// a pair code is 8-24 chars of a-z 0-9 and '-'. It becomes part of the topic name, so keep it unguessable.
inline bool validCode(const char *c) {
  size_t n = strlen(c); if (n < 8 || n > 24) return false;
  for (size_t i = 0; i < n; i++) { char ch = c[i]; if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-')) return false; }
  return true;
}
}  // namespace pairlink
