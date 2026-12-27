// The robot's real clock code (tzParse / tzMinAt / localMinutes / daysLeft, cut out of src/main.cpp) against the truth
// written by tz_cases.js for a phone in a real time zone. Also runs the old behaviour (no clock-change list) for comparison.
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
typedef int32_t lng;                     // the ESP32's long is 32 bits: test with that width
#define long lng
using std::max; using std::min;
struct String {
  std::string s;
  String() {} String(const char *c) : s(c) {} String(const std::string &x) : s(x) {} String(lng v) : s(std::to_string(v)) {}
  String(int64_t v) : s(std::to_string(v)) {}
  unsigned length() const { return s.size(); }
  int indexOf(char c, int from) const { size_t p = s.find(c, from); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(char c) const { return indexOf(c, 0); }
  String substring(unsigned a) const { return a >= s.size() ? String() : String(s.substr(a)); }
  String substring(unsigned a, unsigned b) const { if (b > s.size()) b = s.size(); return a >= b ? String() : String(s.substr(a, b - a)); }
  const char *c_str() const { return s.c_str(); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  friend String operator+(const String &a, const String &b) { return String(a.s + b.s); }
  friend String operator+(const char *a, const String &b) { return String(std::string(a) + b.s); }
  friend String operator+(const String &a, const char *b) { return String(a.s + b); }
};
static lng NOW = 0;
static lng fake_time(void *) { return NOW; }
#define time fake_time
static lng atol_(const char *c) { return (lng)strtoll(c, nullptr, 10); }
#define atol atol_
#include "tz_fn.inc"
#undef long

int main(int argc, char **argv) {
  std::ifstream f(argv[1]); std::string l1, l2, l3, line; std::getline(f, l1); std::getline(f, l2); std::getline(f, l3);
  std::istringstream h(l1); int tz; std::string tzs; h >> tz >> tzs; if (tzs == "-") tzs = "";
  std::vector<lng> at, dy; { std::istringstream t(l2); long long v; while (t >> v) at.push_back((lng)v); } { std::istringstream t(l3); long long v; while (t >> v) dy.push_back((lng)v); }
  long long checks = 0, badNew = 0, badNewMin = 0, badOld = 0, badOldMin = 0; int shown = 0;
  while (std::getline(f, line)) {
    std::istringstream r(line); long long n; int lm; r >> n >> lm; std::vector<int> exp(at.size()); for (auto &e : exp) r >> e;
    NOW = (lng)n;
    for (int mode = 0; mode < 2; mode++) {      // 0 = new robot with the phone's list, 1 = old robot (offset only)
      tzMin = tz; tzSet = mode == 0; tzParse(mode == 0 ? String(tzs) : String(""));
      if (mode == 0 && tzRaw.s != tzs) { printf("  FAIL list did not round-trip: '%s' vs '%s'\n", tzRaw.s.c_str(), tzs.c_str()); return 1; }
      int gotMin = localMinutes();
      if (gotMin != lm) { (mode ? badOldMin : badNewMin)++; if (!mode && shown++ < 5) printf("  FAIL minutes at %lld: %d want %d\n", n, gotMin, lm); }
      for (size_t i = 0; i < at.size(); i++) {
        cdAt = at[i]; cdDay = (i % 2) ? dy[i] : -1; long long got;   // odd targets as a new page sends them (with the date), even ones as an older page (no date)
        if (mode == 1) { lng d = cdAt - NOW; got = d <= 0 ? 0 : (d + 86399) / 86400; }   // the old daysLeft, verbatim
        else got = daysLeft();
        checks += mode == 0;
        if (got != exp[i]) { (mode ? badOld : badNew)++; if (!mode && shown++ < 5) printf("  FAIL days at %lld target %d: %lld want %d\n", n, (int)at[i], got, exp[i]); }
      }
    }
  }
  // dates at the very end of the 32-bit clock (Reviewer B: these used to wrap round to "1 day")
  { NOW = 1797400000; tzMin = tz; tzSet = true; tzParse(String(tzs)); cdDay = -1;
    lng edges[] = {2145916799, 2147483647, 2147483647 - 43200};
    for (lng e : edges) { cdAt = e; lng got = daysLeft(); lng want = (lng)(((int64_t)e - NOW) / 86400);
      if (got < want - 2 || got > want + 2)   /* not midnights: zone offset plus half-day rounding move it by up to 2 */ { printf("  FAIL 2038 edge: target %d shows %d days, want about %d\n", (int)e, (int)got, (int)want); badNew++; } } }
  { tzMin = -300; tzSet = true; tzParse(String(""));                     // robot on New York time
    lng day = 21177;                                                    // 25 Dec 2027 as days since 1970
    cdAt = (lng)(21177LL * 86400 - 11 * 3600);    // Sydney (UTC+11) midnight starting 25 Dec
    cdDay = day; struct { long long ny_local; int want; } cs[] = {
      {21175LL * 86400 + 12 * 3600, 2}, {21176LL * 86400 + 7 * 3600, 1}, {21176LL * 86400 + 20 * 3600, 1},
      {21177LL * 86400 + 8 * 3600, 0}, {21177LL * 86400 + 23 * 3600, 0}, {21178LL * 86400 + 1 * 3600, -2} };
    for (auto &c : cs) { NOW = (lng)(c.ny_local + 300 * 60); lng got = daysLeft();
      if (got != c.want) { printf("  FAIL two zones: NY local %lld shows %d, want %d\n", c.ny_local, (int)got, c.want); badNew++; } } }
  printf("%s: %lld countdown checks: new code %lld wrong, old code %lld wrong; time of day: new %lld wrong, old %lld wrong\n",
         argv[1], checks, badNew, badOld, badNewMin, badOldMin);
  return (badNew || badNewMin) ? 1 : 0;
}
