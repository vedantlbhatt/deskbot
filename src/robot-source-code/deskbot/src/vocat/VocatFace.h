// The robot's face: VoCat Eyes (github.com/velxio/cute-desktop-robot, MIT, see LICENSE) behind a few plain functions,
// plus a small "life" routine that picks faces and animations by itself. main.cpp only needs this file.
// No Arduino code in here: tests/preview_face.cpp runs the same thing on a computer.
#pragma once
#include <stdint.h>

namespace vocat {

// Same order as enum Mood in main.cpp, then the quiet-hours face.
enum Home : uint8_t { H_HAPPY, H_NEUTRAL, H_SLEEPY, H_SURPRISED, H_LOVE, H_WINK, H_SAD, H_ASLEEP, H_COUNT };

bool begin(uint32_t seed);                    // false = no memory for the picture
void invalidate();                            // something else was drawn on the screen: send everything next time
void setHome(uint8_t home);                   // the mood to live in; walks there quickly when it changes
void setLively(bool on);                      // false = no faces or animations of its own, no wandering eyes
void lookAt(float x, float y);                // x -1 left .. 1 right, y -1 up .. 1 down
void shift(int dx, int dy);                   // burn-in drift, pixels
bool show(const char *name);                  // plays an animation, or shows a face for a few seconds. false = unknown name
void frame(uint32_t nowMs);                   // moves and draws one frame. Two pictures take turns: the one before stays untouched meanwhile
bool playing();                               // an animation is running

const uint16_t *pixels();                     // the frame, row by row
uint32_t changedTiles(int tileRow);           // bit n = tile column n differs from the frame before
int tilePx();

int actCount(); const char *actName(int i);
int faceCount(); const char *faceName(int i);

}  // namespace vocat
