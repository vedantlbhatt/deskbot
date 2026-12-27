#!/bin/bash
# cut the motion code out of the real firmware source and run the host test against it
cd "$(dirname "$0")"
SRC=${1:-../deskbot/main.cpp}
awk '/^struct Axis \{/{on=1} /^\/\/ idle life/{on=0} on' "$SRC" | grep -v '^Preferences prefs;' > motion_fn.inc
wc -l motion_fn.inc
for B in 3 2 1 0; do
  g++ -std=c++17 -O1 -w -DBOARD=$B -o mt_$B motion_test.cpp || exit 1
  echo "== BOARD $B"; ./mt_$B | tail -${2:-8}
done
