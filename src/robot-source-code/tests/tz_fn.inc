int tzMin = 0, quietFrom = -1, quietTo = -1; bool quietActive = false; bool tzSet = false;
const int TZ_MAX = 6; long tzAt[TZ_MAX]; int tzTo[TZ_MAX]; int tzN = 0; String tzRaw = "";
long cdAt = 0, cdDay = -1; String cdLabel = "";      // cdDay: the target date as days since 1 Jan 1970 (a calendar date, no zone)
bool timeOk() { return time(nullptr) > 1600000000L; }
int tzMinAt(long t) { int m = tzMin; for (int i = 0; i < tzN; i++) if (t >= tzAt[i]) m = tzTo[i]; return m; }
void tzParse(const String &raw) {                 // "time,offset;time,offset" - times rising, offsets in minutes; bad entries end the list
  tzN = 0; tzRaw = ""; long last = 0; int i = 0;
  while (i < (int)raw.length() && tzN < TZ_MAX) {
    int semi = raw.indexOf(';', i); if (semi < 0) semi = raw.length();
    String e = raw.substring(i, semi); int comma = e.indexOf(',');
    if (comma <= 0) break;
    long t = atol(e.substring(0, comma).c_str()); long o = atol(e.substring(comma + 1).c_str());
    if (t <= last || t < 1600000000L || o < -840 || o > 840) break;
    tzAt[tzN] = t; tzTo[tzN] = (int)o; tzN++; last = t; i = semi + 1;
  }
  for (int k = 0; k < tzN; k++) tzRaw += (k ? ";" : "") + String(tzAt[k]) + "," + String(tzTo[k]);
}
int localMinutes() { if (!timeOk()) return -1; long n = (long)time(nullptr); long t = n + (long)tzMinAt(n) * 60; return (int)(((t % 86400L) + 86400L) % 86400L / 60); }
const long DAYS_OVER = -2;                       // the target day has ended
long dayOfAt(long at) { return (long)(((int64_t)at + (int64_t)tzMinAt(at) * 60 + 43200) / 86400); }   // older pages send only "at"
long daysFor(long at, long day) {                // calendar days from today (in the robot's own zone) to that date: 0 = today
  long n = (long)time(nullptr), d = at - n;
  if (!tzSet) {                                  // no time zone yet: whole 24-hour days (off by one near midnight on a clock-change day)
    if (d > 0) return (d + 86399L) / 86400L;
    return n - at < 86400L ? 0 : DAYS_OVER;
  }
  int64_t today = ((int64_t)n + (int64_t)tzMinAt(n) * 60) / 86400;
  int64_t k = (int64_t)(day >= 0 ? day : dayOfAt(at)) - today;   // 64-bit sums: a date near the 2038 limit must not wrap round
  return k > 0 ? (long)k : k == 0 ? 0 : DAYS_OVER;
}
long daysLeft() { if (!timeOk() || cdAt <= 0) return -1; return daysFor(cdAt, cdDay); }
