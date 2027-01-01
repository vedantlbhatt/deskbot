// Runs the real touch gestures and picture menu (deskbot/touchmenu.h, thumbs.h) on a computer. Needs zlib and the display library's glcdfont.h.
// c++ -std=c++17 -I../deskbot -I<GFX library>/src/font menu_test.cpp -lz ; ./a.out OUTDIR NAMES...   (names in /api/shows order)
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <zlib.h>
#define PROGMEM
#include "glcdfont.h"
#include "thumbs.h"
#include "touchmenu.h"
using namespace touchui;
int bad = 0; void want(bool ok, const char *w) { if (!ok) { if (bad++ < 20) printf("FAIL %s\n", w); } }
struct Gfx {
  uint16_t px[450][600]; int cx = 0, cy = 0, sz = 1; uint16_t col = 0; long off = 0;
  void p(int x, int y, uint16_t c) { if (x < 0 || y < 0 || x > 599 || y > 449) off++; else px[y][x] = c; }
  void fillScreen(uint16_t c) { for (auto &r : px) for (auto &v : r) v = c; }
  void setTextWrap(bool) {} void setTextSize(int s) { sz = s; } void setTextColor(uint16_t c) { col = c; } void setCursor(int x, int y) { cx = x; cy = y; }
  void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) p(x + i, y + j, c); }
  void fillRoundRect(int x, int y, int w, int h, int, uint16_t c) { fillRect(x, y, w, h, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c) { fillRect(x, y, w, 1, c); fillRect(x, y + h - 1, w, 1, c); fillRect(x, y, 1, h, c); fillRect(x + w - 1, y, 1, h, c); }
  void fillCircle(int x, int y, int r, uint16_t c) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r) p(x + i, y + j, c); }
  void draw16bitRGBBitmap(int x, int y, uint16_t *d, int w, int h) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) p(x + i, y + j, *d++); }
  void print(const char *s) { for (; *s; s++, cx += 6 * sz) for (int i = 0; i < 5; i++) for (int j = 0; j < 8; j++) if (font[(uint8_t)*s * 5 + i] >> j & 1) fillRect(cx + i * sz, cy + j * sz, sz, sz, col); }
} g;
std::vector<std::string> names;
uint16_t *thumb(int i) {
  static uint16_t b[THUMB_W * THUMB_H]; uLongf n = sizeof b;
  int r = uncompress((Bytef *)b, &n, THUMB_DATA + THUMB_AT[i], THUMB_AT[i + 1] - THUMB_AT[i]); want(r == Z_OK && n == sizeof b, "picture unpacks"); return b;
}
const char *name(int i) { return names[i].c_str(); }
Event play(Tracker &t, uint32_t &now, int x0, int y0, int x1, int y1, int ms, int missEvery = 0) {   // one touch; returns the event, checks there is only one
  Event got = NONE; int n = 0, k = 0;
  auto f = [&](bool on, int x, int y) { Event e = t.feed(on, x, y, now); now += 20; if (e) { got = e; n++; } };
  for (int m = 0; m <= ms; m += 20) f(!(missEvery && ++k % missEvery == 0), x0 + (x1 - x0) * m / (ms ? ms : 1), y0 + (y1 - y0) * m / (ms ? ms : 1));
  for (int i = 0; i < 6; i++) f(false, 0, 0);
  want(n <= 1, "one event per touch"); return got;
}
int main(int c, char **v) {
  for (int i = 2; i < c; i++) names.push_back(v[i]);
  want(names.size() + 1 == sizeof THUMB_AT / sizeof *THUMB_AT, "as many pictures as names");
  Tracker t; uint32_t now = 0xFFFFF000u;                       // runs across the clock's wrap
  want(play(t, now, 300, 200, 300, 200, 60) == TAP, "tap"); want(play(t, now, 300, 200, 315, 210, 120, 3) == TAP, "shaky tap with lost readings");
  want(play(t, now, 300, 200, 300, 200, 0) == TAP, "very short tap"); want(play(t, now, 300, 200, 305, 200, 1500, 4) == HOLD, "hold");
  want(play(t, now, 400, 200, 200, 230, 200) == SWIPE_LEFT, "left"); want(play(t, now, 200, 200, 400, 180, 200) == SWIPE_RIGHT, "right");
  want(play(t, now, 300, 400, 310, 200, 200) == SWIPE_UP, "up"); want(play(t, now, 300, 100, 310, 300, 200) == SWIPE_DOWN, "down");
  int x, y; for (int m = 0; m < 8; m++) { std::vector<char> seen(600 * 450); for (int rx = 0; rx < 450; rx++) for (int ry = 0; ry < 600; ry++) { toScreen(rx, ry, m, 600, 450, x, y); want(!seen[y * 600 + x]++, "every spot of the glass is its own spot of the picture"); } }
  toScreen(4095, 4095, 1, 600, 450, x, y); want(x == 0 && y == 449, "nonsense reading stays on the screen");
  Menu m; for (auto &n : names) if (&n - &names[0] < 47) m.acts++; m.faces = names.size() - m.acts;
  std::vector<int> hit(names.size());                          // every picture can be reached by tapping, and is the one drawn there
  for (int tab = 0; tab < 2; tab++) {
    want(m.tap(BUTTONS[tab].x + 20, 25) == H_REDRAW && m.tab == tab, "tab");
    for (int p = 0, n = m.pages(); p < n; p++) {
      want(m.page == p, "page"); m.picked = tab == 0 && p == 0 ? m.item(5) : -1; draw(&g, m, THUMB_W, THUMB_H, thumb, name);
      if (c > 2) { std::string f = std::string(v[1]) + "/menu" + std::to_string(tab) + std::to_string(p) + ".raw"; if (FILE *o = fopen(f.c_str(), "wb")) { fwrite(g.px, 1, sizeof g.px, o); fclose(o); } }
      for (int s = 0; s < PER; s++) { m.picked = -1; Hit h = m.tap(s % 4 * 150 + 75, HEAD + s / 4 * 122 + 60); if (h == H_PICK) hit[m.picked]++; else want(m.item(p * PER + s) < 0, "empty place"); }
      if (p & 1) m.tap(BUTTONS[4].x + 20, 25); else m.swipe(SWIPE_LEFT);
    }
    want(m.page == 0, "after the last page comes the first");
    m.tap(BUTTONS[3].x + 20, 25); want(m.page == m.pages() - 1, "back from the first page"); m.swipe(SWIPE_RIGHT);
  }
  for (int h : hit) want(h == 1, "each picture is in exactly one place");
  want(m.tap(560, 25) == H_CLOSE && m.swipe(SWIPE_DOWN) == H_CLOSE && m.tap(200, 25) == H_REDRAW && m.tap(280, 25) == H_SURPRISE && m.tap(490, 25) == H_PHONE && m.tap(345, 25) == H_PHOTOS, "buttons");
  for (int i = 0; i < 300000; i++) { m.tap(rand() % 600, rand() % 450); m.swipe((Event)(rand() % 7)); want(m.page >= 0 && m.page < m.pages() && m.picked < (int)names.size(), "stays in range"); }
  want(g.off == 0, "nothing is drawn off the screen");
  char l[24]; for (auto &n : names) { label(n.c_str(), l); want(strlen(l) <= 12, "label fits"); }
  printf("%zu pictures, %d faults\n", names.size(), bad); return bad != 0;
}
