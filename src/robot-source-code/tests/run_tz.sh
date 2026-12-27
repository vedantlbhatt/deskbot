#!/bin/bash
# Robot clock code vs real time zones: quiet-hours time of day and countdown days, two years each, set up at four moments.
cd "$(dirname "$0")"
awk '/^int tzMin = 0/{p=1} /^bool quietAt/{p=0} p' ../deskbot/main.cpp > tz_fn.inc
awk '/^const long DAYS_OVER/{p=1} /^void idleLife\(\)/{p=0} p' ../deskbot/main.cpp >> tz_fn.inc
sed -i -E 's/([0-9])L\b/\1/g' tz_fn.inc          # drop L suffixes: with long = 32 bits in the test, every sum is then done at the ESP32's width
g++ -O2 -std=c++17 -fsanitize=undefined -fno-sanitize-recover tz_test.cpp -o tz_test || exit 2
rc=0
for z in America/New_York America/Los_Angeles Europe/London Australia/Sydney Asia/Kolkata America/Sao_Paulo; do
  for s in 1798761600 1805000000 1815000000 1828000000; do     # Jan 2027, Mar 2027 (just before the US change), Jul 2027, Dec 2027
    TZ=$z node tz_cases.js ../deskbot/page.h $s tzc.txt > /dev/null || exit 2
    ./tz_test tzc.txt | sed "s#tzc.txt#$z from $s#" || rc=1
  done
done
rm -f tzc.txt; exit $rc
