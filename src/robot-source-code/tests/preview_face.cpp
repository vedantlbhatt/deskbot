// Runs the robot's real face code on a computer.
//   preview_face check           every face and animation, plus 2 simulated hours of idle life per mood; checks that every
//                                changed pixel lies in a tile reported as changed (the robot only sends those tiles)
//   preview_face dump DIR NAME.. writes frames of each face/animation as raw RGB565 (600 x 450), 15 a second
//   preview_face life DIR SECS   the same for the happy robot left alone
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../deskbot/src/vocat/VocatFace.h"
static const int W = 600, H = 450;
static uint32_t t = 1000;
static std::vector<uint16_t> glass(W * H, 0);      // what the robot's screen would show
static long bad = 0, frames = 0, tiles = 0; static int maxTiles = 0;

static void step(uint32_t ms) {
  t += ms; vocat::frame(t); frames++;
  const uint16_t *p = vocat::pixels(); int T = vocat::tilePx(), n = 0;
  for (int ty = 0; ty < H / T; ty++) { uint32_t m = vocat::changedTiles(ty);
    if (m >> (W / T)) { bad++; printf("tile bit outside the screen\n"); }
    for (int tx = 0; tx < W / T; tx++) if (m >> tx & 1) { n++;
      for (int y = ty * T; y < (ty + 1) * T; y++) memcpy(&glass[y * W + tx * T], p + y * W + tx * T, T * 2); } }
  tiles += n; if (n > maxTiles) maxTiles = n;
  if (memcmp(glass.data(), p, W * H * 2)) { if (bad++ < 5) printf("stale pixels at t=%u\n", t); }
}
static void dump(const std::string &dir, const std::string &name, int i) {
  char f[600]; snprintf(f, sizeof f, "%s/%s_%04d.raw", dir.c_str(), name.c_str(), i);
  FILE *o = fopen(f, "wb"); if (!o) { perror(f); exit(2); } fwrite(vocat::pixels(), 2, W * H, o); fclose(o);
}
int main(int c, char **v) {
  if (c < 2 || !vocat::begin(7)) return 2;
  std::string cmd = v[1];
  if (cmd == "check") {
    for (int i = 0; i < 100; i++) step(33);
    std::vector<std::string> all;
    for (int i = 0; i < vocat::faceCount(); i++) all.push_back(vocat::faceName(i));
    for (int i = 0; i < vocat::actCount(); i++) all.push_back(vocat::actName(i));
    for (auto &n : all) { if (!vocat::show(n.c_str())) { bad++; printf("unknown %s\n", n.c_str()); } vocat::shift((int)(frames % 7) - 3, (int)(frames % 5) - 2); for (int i = 0; i < 330; i++) step(33); }
    if (vocat::show("nonsense")) { bad++; printf("accepted a wrong name\n"); }
    vocat::invalidate(); std::fill(glass.begin(), glass.end(), 0xABCD); step(33);       // after a text or a picture: everything is sent
    printf("%zu faces and animations, %ld frames, %ld faults, tiles sent: average %.0f, most %d of %d\n", all.size(), frames, bad, (double)tiles / frames, maxTiles, W * H / 900);
    for (int h = 0; h < vocat::H_COUNT; h++) { vocat::setHome(h); long f0 = frames, t0 = tiles; for (int i = 0; i < 20000; i++) step(i % 50 ? 33 : 400); printf("life in mood %d: %ld frames, average tiles %.0f\n", h, frames - f0, (double)(tiles - t0) / (frames - f0)); }
    printf("faults: %ld\n", bad); return bad ? 1 : 0;
  }
  if (cmd == "stream") {                                // for make_gallery.py: every face and animation, 21 frames each, to stdout
    int part = atoi(v[2]), parts = atoi(v[3]), A = vocat::actCount(), N = A + vocat::faceCount();
    vocat::setLively(false); for (int i = 0; i < 90; i++) step(33);
    for (int k = part; k < N; k += parts) { vocat::show(k < A ? vocat::actName(k) : vocat::faceName(k - A)); for (int i = 1; i <= 210; i++) { step(33); if (i % 10 == 0) { putchar(vocat::playing()); fwrite(vocat::pixels(), 2, W * H, stdout); } } for (int i = 0; i < 120; i++) step(33); }
    return bad != 0;
  }
  if (cmd == "names") { for (int i = 0; i < vocat::actCount(); i++) puts(vocat::actName(i)); for (int i = 0; i < vocat::faceCount(); i++) puts(vocat::faceName(i)); return 0; }
  std::string dir = v[2];
  for (int i = 0; i < 90; i++) step(33);
  if (cmd == "life") { int n = atoi(v[3]) * 15; for (int i = 0; i < n; i++) { step(33); step(34); dump(dir, "life", i); } return bad != 0; }
  for (int a = 3; a < c; a++) { vocat::setLively(false); if (!vocat::show(v[a])) { printf("unknown %s\n", v[a]); return 2; } for (int i = 0; i < 105; i++) { step(33); step(34); dump(dir, v[a], i); } for (int i = 0; i < 120; i++) step(33); }
  return bad != 0;
}
