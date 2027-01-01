// Finger gestures and the on-screen picture menu of the 2.41-inch robot. No hardware in here, so tests/menu_test.cpp can run all of it on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

namespace touchui {
enum Event : uint8_t { NONE, TAP, HOLD, SWIPE_LEFT, SWIPE_RIGHT, SWIPE_UP, SWIPE_DOWN };

// The touch chip counts like the upright glass (450 wide, 600 high); the picture lies on its side. map: bit 0 = turned the other way round,
// bit 1 = mirrored left-right, bit 2 = mirrored top-bottom.
inline void toScreen(int rx, int ry, uint8_t map, int W, int H, int &x, int &y) {
  if (map & 1) { x = W - 1 - ry; y = rx; } else { x = ry; y = H - 1 - rx; }
  if (map & 2) x = W - 1 - x;
  if (map & 4) y = H - 1 - y;
  x = x < 0 ? 0 : x >= W ? W - 1 : x; y = y < 0 ? 0 : y >= H ? H - 1 : y;
}

struct Tracker {                       // feed it every reading; it answers with at most one event per touch
  int x0 = 0, y0 = 0; uint32_t t0 = 0; uint8_t misses = 0; bool down = false, done = false;
  Event feed(bool on, int x, int y, uint32_t now) {
    if (on) {
      misses = 0;
      if (!down) { down = true; done = false; x0 = x; y0 = y; t0 = now; return NONE; }
      if (done) return NONE;
      int dx = x - x0, dy = y - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
      if (ax > 70 || ay > 70) { done = true; return ax >= ay ? (dx < 0 ? SWIPE_LEFT : SWIPE_RIGHT) : (dy < 0 ? SWIPE_UP : SWIPE_DOWN); }
      if (now - t0 >= 700 && ax < 35 && ay < 35) { done = true; return HOLD; }
      return NONE;
    }
    if (!down || ++misses < 2) return NONE;     // one missed reading is not a lifted finger
    down = false; return done ? NONE : TAP;
  }
};

// ---- the menu: 4 x 3 pictures a page, big buttons on top
const int HEAD = 58, CW = 150, CH = 122, COLS = 4, ROWS = 3, PER = COLS * ROWS;
struct Button { int16_t x, w; const char *text; };
const int NB = 8;
const Button BUTTONS[NB] = {{2, 124, "Animations"}, {130, 72, "Faces"}, {206, 98, "Surprise"}, {388, 44, "<"}, {436, 44, ">"}, {484, 62, "Phone"}, {550, 48, "X"}, {308, 76, "Photos"}};
enum Hit { H_NOTHING, H_REDRAW, H_PICK, H_SURPRISE, H_PHONE, H_PHOTOS, H_CLOSE };

struct Menu {
  int acts = 0, faces = 0, tab = 0, page = 0, picked = -1;
  int count() const { return tab ? faces : acts; }
  int pages() const { return (count() + PER - 1) / PER; }
  int item(int pos) const {            // position in the tab -> number in the gallery. The first 13 animations look plain in a still picture: last.
    if (pos < 0 || pos >= count()) return -1;
    return tab ? acts + pos : acts > 13 ? (pos + 13) % acts : pos;
  }
  void turn(int by) { int n = pages(); if (n) page = (page + by + n) % n; }
  Hit tap(int x, int y) {
    if (y < HEAD) {
      int b = -1; for (int i = 0; i < NB; i++) if (x >= BUTTONS[i].x - 2 && x < BUTTONS[i].x + BUTTONS[i].w + 2) b = i;
      if (b < 0) return H_NOTHING;
      if (b < 2) { tab = b; page = 0; return H_REDRAW; }
      if (b == 2) return H_SURPRISE;
      if (b == 5) return H_PHONE;
      if (b == 6) return H_CLOSE;
      if (b == 7) return H_PHOTOS;
      turn(b == 3 ? -1 : 1); return H_REDRAW;
    }
    int c = x / CW, r = (y - HEAD) / CH; if (c >= COLS || r >= ROWS) return H_NOTHING;
    int k = item(page * PER + r * COLS + c); if (k < 0) return H_NOTHING;
    picked = k; return H_PICK;
  }
  Hit swipe(Event e) {
    if (e == SWIPE_LEFT) turn(1); else if (e == SWIPE_RIGHT) turn(-1); else if (e == SWIPE_DOWN) return H_CLOSE; else return H_NOTHING;
    return H_REDRAW;
  }
};

inline void label(const char *name, char *out) {      // "EyeRoll" -> "Eye Roll", unless that gets too wide
  int n = 0; for (const char *p = name; *p && n < 20; p++) { if (p > name && *p >= 'A' && *p <= 'Z' && p[-1] >= 'a' && p[-1] <= 'z') out[n++] = ' '; out[n++] = *p; }
  out[n] = 0;
  if (n > 12) { strncpy(out, name, 12); out[12] = 0; }
}

// thumb(i) gives the TW x TH picture or nullptr, name(i) its name
template <class G, class Thumb, class Name> void draw(G *g, const Menu &m, int TW, int TH, Thumb thumb, Name name) {
  const uint16_t BG = 0x0000, BTN = 0x39A5, ON = 0xE3C7, DIM = 0x8C71;
  g->fillScreen(BG); g->setTextWrap(false); g->setTextSize(2);
  for (int i = 0; i < NB; i++) {
    const Button &b = BUTTONS[i]; bool on = i == m.tab; int tw = (int)strlen(b.text) * 12 - 2;
    g->fillRoundRect(b.x, 5, b.w, 46, 10, on ? ON : BTN); g->setTextColor(on ? BG : 0xFFFF); g->setCursor(b.x + (b.w - tw) / 2, 21); g->print(b.text);
  }
  char t[24];
  for (int s = 0; s < PER; s++) {
    int k = m.item(m.page * PER + s); if (k < 0) break;
    int x = s % COLS * CW, y = HEAD + s / COLS * CH; bool on = k == m.picked;
    if (on) g->fillRoundRect(x + 5, y, CW - 10, CH - 2, 8, ON);
    uint16_t *p = thumb(k);
    if (p) g->draw16bitRGBBitmap(x + (CW - TW) / 2, y + 4, p, TW, TH);
    g->drawRect(x + (CW - TW) / 2 - 1, y + 3, TW + 2, TH + 2, on ? ON : BTN);
    label(name(k), t); g->setTextColor(on ? BG : 0xFFFF); g->setCursor(x + (CW - (int)strlen(t) * 12 + 2) / 2, y + 103); g->print(t);
  }
  for (int i = 0, n = m.pages(); i < n; i++) g->fillCircle(300 + (i * 2 - n + 1) * 10, 436, i == m.page ? 5 : 3, i == m.page ? ON : DIM);
}
}  // namespace touchui
