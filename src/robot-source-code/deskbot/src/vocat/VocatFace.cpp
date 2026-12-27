#include "VocatFace.h"

#include "face/FaceEngine.h"

namespace vocat {
namespace {

Canvas canvas[2];
int cur = 0;
bool sendAll = true, sendAllNow = true;
FaceEngine face;
Rng rng;
uint8_t home = H_HAPPY;
bool lively = true, visiting = false, homeDirty = false;
uint32_t now = 0, nextAt = 0;
int lastAct = -1;

struct Life {
  uint8_t home;             // the face it rests on
  uint8_t moods;            // animations it may pick by itself (moods they are marked for); 0 = none
  uint8_t faces[12];        // faces it visits; EX_NONE ends the list
};
// Order of enum Home.
const Life LIFE[H_COUNT] = {
    {EX_HAPPY, IN_MOOD(MOOD_HAPPY) | IN_MOOD(MOOD_NORMAL),
     {EX_NORMAL, EX_GLEE, EX_EXCITED, EX_CURIOUS, EX_PROUD, EX_CHEEKY, EX_SMUG, EX_MISCHIEF, EX_SINGING, EX_STARSTRUCK, EX_AWE, EX_LAUGH}},
    {EX_NORMAL, IN_MOOD(MOOD_NORMAL),
     {EX_CURIOUS, EX_FOCUSED, EX_SKEPTIC, EX_THINKING, EX_ATTENTIVE, EX_BORED, EX_OVAL, EX_SQUINT, EX_NONE}},
    {EX_SLEEPY, IN_MOOD(MOOD_SLEEPY), {EX_YAWN, EX_TIRED, EX_ASLEEP, EX_NONE}},
    {EX_SURPRISED, 0, {EX_NONE}},
    {EX_LOVE, 0, {EX_SHY, EX_STARSTRUCK, EX_NONE}},
    {EX_WINK, 0, {EX_CHEEKY, EX_SMUG, EX_NONE}},
    {EX_SAD, IN_MOOD(MOOD_SAD), {EX_LONELY, EX_PLEADING, EX_CRYING, EX_WORRIED, EX_NONE}},
    {EX_ASLEEP, 0, {EX_NONE}},
};

void restFor(int lo, int hi) { nextAt = now + (uint32_t)rng.rangeInt(lo, hi); }

int pickAct(uint8_t moods) {
  int seen = 0, pick = -1;
  for (int i = 0; i < Acts::count(); i++) {
    if (!(Acts::get(i).moods & moods) || i == lastAct) continue;
    if (rng.rangeInt(0, ++seen) == 0) pick = i;      // every candidate equally likely
  }
  return pick;
}

void live() {
  if (homeDirty) {
    homeDirty = false; visiting = false;
    face.goTo(LIFE[home].home, true);
    restFor(6000, 10000);
    return;
  }
  if (face.busy()) { if ((int32_t)(nextAt - now) < 1500) nextAt = now + 1500; return; }
  if ((int32_t)(now - nextAt) < 0) return;
  const Life &l = LIFE[home];
  if (visiting) { visiting = false; face.goTo(l.home); restFor(4000, 9000); return; }
  if (!lively) return;
  int n = 0; while (n < 12 && l.faces[n] != EX_NONE) n++;
  int act = l.moods && rng.chance(0.45f) ? pickAct(l.moods) : -1;
  if (act >= 0) { lastAct = act; face.playAct(act, l.home); restFor(5000, 10000); }
  else if (n) { face.goTo(l.faces[rng.rangeInt(0, n)]); visiting = true; restFor(3000, 5500); }
}

}  // namespace

bool begin(uint32_t seed) {
  if (!canvas[0].begin() || !canvas[1].begin()) return false;
  rng.seed(seed);
  face.begin(seed ^ 0x5EEDu, EX_ASLEEP);             // wakes up from sleep when the robot starts
  homeDirty = true;
  return true;
}
void invalidate() { sendAll = true; }
bool playing() { return face.showing(); }
void setHome(uint8_t h) { if (h < H_COUNT && h != home) { home = h; homeDirty = true; } }
void setLively(bool on) { lively = on; face.setAutoGaze(on); }
void lookAt(float x, float y) { face.lookAt(x, -y, 1800); }
void shift(int dx, int dy) { fuOriginX = FU_HOME_X + dx; fuOriginY = FU_HOME_Y + dy; }

bool show(const char *name) {
  int a = Acts::find(name);
  if (a >= 0) { face.stopShow(); homeDirty = visiting = false; face.playAct(a, LIFE[home].home); restFor(5000, 9000); return true; }
  uint8_t e = Expressions::find(name);
  if (e >= EX_COUNT) return false;
  homeDirty = false; visiting = true; face.goTo(e, true); nextAt = now + 7000;
  return true;
}

void frame(uint32_t nowMs) {
  now = nowMs;
  live();
  face.update(nowMs);
  face.takeChirp();                                  // this robot makes its own sounds
  cur ^= 1; sendAllNow = sendAll; sendAll = false;
  face.render(canvas[cur]);
}

const uint16_t *pixels() { return canvas[cur].pixels(); }
uint32_t changedTiles(int row) { return sendAllNow ? (1u << TILES_X) - 1u : canvas[0].litTiles(row) | canvas[1].litTiles(row); }
int tilePx() { return TILE_PX; }
int actCount() { return Acts::count(); }
const char *actName(int i) { return Acts::get(i).name; }
int faceCount() { return EX_COUNT; }
const char *faceName(int i) { return Expressions::name((uint8_t)i); }

}  // namespace vocat
