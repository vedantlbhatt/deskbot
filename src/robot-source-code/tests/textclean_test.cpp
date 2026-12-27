// Host test of ../deskbot/textclean.h: what phones type must come out as characters the screen font has.
#include "../deskbot/textclean.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>
static int fails = 0; static long checks = 0;
static std::string C(const std::string &s, size_t maxChars = 160) { char out[512]; textclean::clean(s.data(), s.size(), out, sizeof out, maxChars); return out; }
static void eq(const std::string &in, const std::string &want, const char *what) {
  std::string got = C(in); checks++;
  if (got != want) { fails++; printf("FAIL %s: got [", what); for (unsigned char c : got) printf(c < 32 || c > 126 ? "\\x%02x" : "%c", c); printf("] want [%s]\n", want.c_str()); }
}
int main() {
  eq("hello", "hello", "plain");
  eq("I\xE2\x80\x99m here", "I'm here", "iPhone curly apostrophe");
  eq("\xE2\x80\x9Chi\xE2\x80\x9D", "\"hi\"", "curly double quotes");
  eq("wait\xE2\x80\xA6", "wait...", "ellipsis");
  eq("a\xE2\x80\x94" "b \xE2\x80\x93 c", "a-b - c", "long dashes");
  eq("love you \xE2\x9D\xA4\xEF\xB8\x8F", "love you \x03", "red heart + variation selector");
  eq("\xF0\x9F\x92\x95\xF0\x9F\x92\x96", "\x03\x03", "two hearts emoji");
  eq("hi \xF0\x9F\x98\x8A", "hi \x01", "smiling face");
  eq("ok \xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD done", "ok done", "thumbs up + skin tone dropped, spaces squeezed");
  eq("\xF0\x9F\x91\xA9\xE2\x80\x8D\xE2\x9D\xA4\xEF\xB8\x8F\xE2\x80\x8D\xF0\x9F\x91\xA8", "\x03", "couple-with-heart sequence leaves the heart");
  eq("caf\xC3\xA9 ma\xC3\xB1" "ana \xC3\x9C" "ber", "cafe manana Uber", "accents");
  eq("  two  spaces  ", "two spaces", "squeeze + trim");
  eq("line1\r\nline2\n", "line1\nline2", "newlines");
  eq("tab\there", "tab here", "tab");
  eq("\x01\x02\x03\x0E\x7F" "x", "\x01\x03\x0E" "x", "control bytes dropped except the font's smiley, heart and note");
  { std::string once = C("I \xE2\x9D\xA4 you \xF0\x9F\x98\x80 \xE2\x99\xAA"); checks++; if (C(once) != once || once != "I \x03 you \x01 \x0E") { fails++; printf("FAIL: cleaning twice changes the text (saved message after a reboot)\n"); } }
  eq("\xFF\xFE\xC0\x80" "ok", "ok", "broken bytes");
  eq("\xE2\x80", "", "cut-off sequence at the end");
  eq("\xED\xA0\x80" "a", "a", "surrogate");
  eq("\xE4\xBD\xA0\xE5\xA5\xBD", "", "other scripts: nothing rather than junk");
  eq("5\xC2\xA0" "km", "5 km", "non-breaking space");
  eq("\"quote\" \\slash", "\"quote\" \\slash", "ASCII quote and backslash stay (not used inside the status report)");
  eq("\xC5\x81ukasz, Pawe\xC5\x82, Dvo\xC5\x99\xC3\xA1k, \xC5\x9Eule, \xC4\xB0pek, Nguy\xE1\xBB\x85n, \xC8\x98tefan", "Lukasz, Pawel, Dvorak, Sule, Ipek, Nguyen, Stefan", "accents outside Latin-1");
  eq("Stra\xC3\x9F" "e \xC3\x86 \xC2\xA3" "3 \xC2\xBFQu\xC3\xA9?", "Strasse AE L3 Que?", "sharp s, AE, pound, Spanish marks");
  eq("sad \xF0\x9F\x92\x94", "sad", "broken heart is not a heart");
  eq("\xF0\x9F\x98\x88\xF0\x9F\x98\x8F ok", "ok", "devil and smirk are not smiles");
  eq("\nHi\n\n\n\n\nbye\n", "Hi\n\nbye", "no leading newline, at most one empty line");
  eq("a \n \n b", "a\n\nb", "spaces around newlines");
  eq("\xC6\x8Fli \xC9\x99", "Eli e", "schwa");
  eq("Add \xC2\xBD cup, 20\xC2\xB0" "C, 5 \xE2\x82\xAC", "Add 1/2 cup, 20oC, 5 EUR", "fractions, degree, euro");
  eq("1\xC2\xBD hours", "1 1/2 hours", "mixed number keeps a space");
  // length limits
  { std::string s(500, 'a'); checks++; if (C(s).size() != 160) { fails++; printf("FAIL: long text not cut at 160\n"); } }
  { std::string s; for (int i = 0; i < 100; i++) s += "\xE2\x80\xA6"; std::string g = C(s); checks++; if (g.size() != 159 || g.find_first_not_of('.') != std::string::npos) { fails++; printf("FAIL: ellipsis run cut wrongly (%zu)\n", g.size()); } }
  { std::string s; for (int i = 0; i < 60; i++) s += "\xF0\x9F\x92\x95"; checks++; if (C(s, 24).size() != 24) { fails++; printf("FAIL: 24-character cut\n"); } }
  { char out[8]; size_t n = textclean::clean("abcdefghijklmnop", 16, out, sizeof out, 160); checks++; if (n != 7 || strlen(out) != 7) { fails++; printf("FAIL: small buffer\n"); } }
  // random bytes: never overruns, output only holds drawable characters, always terminated
  uint32_t r = 99;
  for (int t = 0; t < 400000; t++) {
    char in[64]; int n = 0; r = r * 1664525u + 1013904223u; int len = (r >> 8) % 64;
    for (int i = 0; i < len; i++) { r = r * 1664525u + 1013904223u; uint32_t k = (r >> 9) % 10; in[n++] = k < 4 ? (char)(32 + (r >> 16) % 95) : k < 5 ? ' ' : (char)(r >> 16); }
    char out[40]; memset(out, 0x55, sizeof out); size_t cap = 1 + (r >> 5) % 32; size_t mx = (r >> 11) % 40;
    size_t o = textclean::clean(in, n, out, cap, mx); checks++;
    bool bad = o >= cap || o > mx || out[o] != 0 || ((unsigned char)out[cap] != 0x55 && cap < sizeof out);
    for (size_t i = 0; i < o && !bad; i++) { unsigned char c = out[i]; if (!(c == '\n' || c == 1 || c == 3 || c == 14 || (c >= 32 && c < 127))) bad = true; }
    if (o && (out[0] == ' ' || out[o - 1] == ' ')) bad = true;
    if (bad) { fails++; if (fails < 10) printf("FAIL random case %d (o=%zu cap=%zu mx=%zu)\n", t, o, cap, mx); }
  }
  // host names
  { char h[64]; textclean::hostOnly("broker.hivemq.com", h, sizeof h); checks++; if (strcmp(h, "broker.hivemq.com")) { fails++; printf("FAIL host plain\n"); }
    textclean::hostOnly("ev\"il\\.com\n{}", h, sizeof h); checks++; if (strcmp(h, "evil.com")) { fails++; printf("FAIL host strip: %s\n", h); } }
  printf("%ld checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
