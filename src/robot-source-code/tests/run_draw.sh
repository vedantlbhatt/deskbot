#!/bin/bash
# Real drawText/drawCountdown/orbitStep from src/main.cpp, on every screen size, all 8 drift positions.
cd "$(dirname "$0")"
awk '/^int orbX = 0/{p=1} /^void drawEyes\(\)/{p=0} p' ../deskbot/main.cpp > orbit_fn.inc
awk '/^void drawText\(\)/{p=1} /^void drawImage\(\)/{p=0} p' ../deskbot/main.cpp > drawtext_fn.inc
awk '/^void drawCountdown\(\)/{p=1} /^void render\(\)/{p=0} p' ../deskbot/main.cpp > countdown_fn.inc
rc=0
for b in "280 240 0" "128 64 1" "448 368 0" "600 450 0"; do
  set -- $b
  g++ -O2 -std=c++17 -DSW=$1 -DSH=$2 -DMONO=$3 draw_test.cpp -o dt_$1 || exit 2
  ./dt_$1 || rc=1
done
exit $rc
