// Host test for the pair-link protocol:  g++ -std=c++17 -fsanitize=address,undefined pairlink_test.cpp && ./a.out
#include "../deskbot/pairlink.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <random>
using namespace pairlink;
int main() {
  std::mt19937 rng(7);
  std::vector<uint8_t> src(RIMG_BYTES), dst(RIMG_BYTES, 0);
  for (auto &b : src) b = rng();
  uint8_t pkt[MAX_PACKET];
  Receiver rx; rx.self = 0xB0B0B0B0; rx.img = dst.data();
  const uint32_t A = 0xA1A1A1A1;
  // simple messages
  size_t n = encode(pkt, sizeof pkt, A, POKE); assert(n == HEADER && rx.handle(pkt, n) == POKE);
  n = encode(pkt, sizeof pkt, A, TEXT, "miss you"); assert(rx.handle(pkt, n) == TEXT && !strcmp(rx.text, "miss you"));
  n = encode(pkt, sizeof pkt, A, MOOD, "love"); assert(rx.handle(pkt, n) == MOOD && !strcmp(rx.text, "love"));
  // own echo ignored
  n = encode(pkt, sizeof pkt, rx.self, POKE); assert(rx.handle(pkt, n) == 0);
  // over-long text is clipped by the encoder, never overflows
  std::string big(500, 'x'); n = encode(pkt, sizeof pkt, A, TEXT, big.c_str()); assert(n == HEADER + TEXT_MAX && rx.handle(pkt, n) == TEXT && strlen(rx.text) == TEXT_MAX);
  // garbage / truncated
  uint8_t junk[40]; for (auto &b : junk) b = rng(); assert(rx.handle(junk, sizeof junk) == 0); assert(rx.handle(pkt, 3) == 0);
  // image: shuffled order with duplicates completes exactly once
  std::vector<int> order; for (int i = 0; i < CHUNKS; i++) { order.push_back(i); if (i % 3 == 0) order.push_back(i); }
  std::shuffle(order.begin(), order.end(), rng);
  int done = 0;
  for (int i : order) { n = encodeChunk(pkt, sizeof pkt, A, 42, i, src.data()); assert(n && n <= MAX_PACKET); if (rx.handle(pkt, n) == IMAGE) done++; }
  assert(done == 1 && src == dst);
  // a lost chunk never completes; a new transfer id restarts cleanly
  std::fill(dst.begin(), dst.end(), 0); done = 0;
  for (int i = 0; i < CHUNKS; i++) { if (i == 5) continue; n = encodeChunk(pkt, sizeof pkt, A, 43, i, src.data()); if (rx.handle(pkt, n) == IMAGE) done++; }
  assert(done == 0);
  for (int i = 0; i < CHUNKS; i++) { n = encodeChunk(pkt, sizeof pkt, A, 44, i, src.data()); if (rx.handle(pkt, n) == IMAGE) done++; }
  assert(done == 1 && src == dst);
  // malformed chunk (bad index / wrong length) rejected
  n = encodeChunk(pkt, sizeof pkt, A, 45, 0, src.data()); pkt[HEADER + 3] = 200; assert(rx.handle(pkt, n) == 0);
  n = encodeChunk(pkt, sizeof pkt, A, 45, 0, src.data()); assert(rx.handle(pkt, n - 1) == 0);
  assert(encodeChunk(pkt, sizeof pkt, A, 45, CHUNKS, src.data()) == 0);
  // fuzz: random packets must never crash (ASan/UBSan catch overruns)
  for (int k = 0; k < 200000; k++) { size_t len = rng() % MAX_PACKET + 1; std::vector<uint8_t> f(len); for (auto &b : f) b = rng(); f[0] = MAGIC; if (len > 1) f[1] = VERSION; if (len > 6) f[6] = "PTMGIHV"[rng() % 7]; if (len > 12 && rng() % 2) { f[11] = 0; f[12] = CHUNKS; } rx.handle(f.data(), len); }
  // move messages
  { float a = 9, b = 9; assert(parseMove("30.5,-12", a, b) && a == 30.5f && b == -12.f);
    assert(parseMove("-180,90", a, b)); assert(!parseMove("181,0", a, b)); assert(!parseMove("0,91", a, b));
    assert(!parseMove("", a, b) && !parseMove("12", a, b) && !parseMove("12,", a, b) && !parseMove(",3", a, b) && !parseMove("1,2,3", a, b) && !parseMove("nan,1", a, b) && !parseMove("1,2x", a, b));
    n = encode(pkt, sizeof pkt, A, MOVE, "20.0,-5.0"); assert(rx.handle(pkt, n) == MOVE && parseMove(rx.text, a, b) && a == 20.f && b == -5.f); }
  // colour picture -> one-colour 128x64 screen: only black/white, letterboxed, white stays white, black stays black, grey is ~half
  { std::vector<uint16_t> im(RIMG_W * RIMG_H), o(128 * 64, 0x1234);
    for (int v = 0; v < 3; v++) { uint16_t c = v == 0 ? 0xFFFF : v == 1 ? 0 : 0x8410; std::fill(im.begin(), im.end(), c); toMono(im.data(), o.data(), 128, 64);
      int on = 0, bad = 0, in = 0; for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) { uint16_t p = o[y * 128 + x]; if (p != 0 && p != 0xFFFF) bad++; if (p) on++; }
      int dw = 64 * RIMG_W / RIMG_H; in = dw * (dw * RIMG_H / RIMG_W); assert(!bad);
      if (v == 0) assert(on == in); if (v == 1) assert(on == 0); if (v == 2) assert(on > in * 4 / 10 && on < in * 6 / 10); }
    // odd sizes must not read or write out of bounds (ASan)
    for (auto wh : {std::pair<int,int>{128, 64}, {64, 128}, {1, 1}, {280, 240}, {7, 300}}) { std::vector<uint16_t> t(wh.first * wh.second); for (auto &q : im) q = rng(); toMono(im.data(), t.data(), wh.first, wh.second); } }
  // stretch to any colour frame: exact fit keeps corners, letterbox bars are black, odd sizes stay in bounds (ASan)
  { std::vector<uint16_t> im(RIMG_W * RIMG_H); for (size_t i = 0; i < im.size(); i++) im[i] = (uint16_t)(i * 7 + 1) | 1;
    std::vector<uint16_t> o(448 * 368, 0x1234); scaleTo(im.data(), o.data(), 448, 368);
    int dw = 368 * RIMG_W / RIMG_H, x0 = (448 - dw) / 2; assert(dw == 429 && x0 == 9);
    assert(o[0] == 0 && o[x0 - 1] == 0 && o[x0] == im[0] && o[447] == 0 && o[x0 + dw - 1] == im[RIMG_W - 1] && o[(size_t)367 * 448 + x0] == im[(RIMG_H - 1) * RIMG_W]);
    int black = 0; for (auto v : o) black += v == 0; assert(black == 368 * (448 - dw));
    std::vector<uint16_t> e(280 * 240), u2(280 * 240); scaleTo(im.data(), e.data(), 280, 240); upscale2x(im.data(), u2.data()); assert(e == u2);
    for (auto wh : {std::pair<int,int>{1, 1}, {3, 400}, {400, 3}, {140, 120}, {139, 121}}) { std::vector<uint16_t> t(wh.first * wh.second, 7); scaleTo(im.data(), t.data(), wh.first, wh.second); } }
  // upscale
  std::vector<uint16_t> s(RIMG_W * RIMG_H), d(280 * 240); for (size_t i = 0; i < s.size(); i++) s[i] = i;
  upscale2x(s.data(), d.data()); assert(d[0] == s[0] && d[1] == s[0] && d[280] == s[0] && d[279] == s[139] && d[280 * 239 + 279] == s.back());
  assert(validCode("abcd-1234-efgh") && !validCode("short") && !validCode("Has Space!!") && !validCode("abc/def/ghi#"));
  printf("pairlink: all tests passed (%d chunks of %zu bytes)\n", CHUNKS, CHUNK);
}
