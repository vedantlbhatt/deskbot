// textclean.h: turns what a phone keyboard sends (UTF-8) into the 1-byte characters the screen's built-in font can draw.
// Without this an iPhone's curly apostrophe (the default "smart punctuation") shows as three junk symbols, and an emoji as four.
// No Arduino dependencies: the same file is compiled into the host test (test/textclean_test.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace textclean {

// --- generated latin tables (by _gen_latin.py from the Unicode database: each letter without its accents, two bytes per letter)
static const char LAT_EXT[] = "A\0a\0A\0a\0A\0a\0C\0c\0C\0c\0C\0c\0C\0c\0D\0d\0D\0d\0E\0e\0E\0e\0E\0e\0E\0e\0E\0e\0G\0g\0G\0g\0G\0g\0G\0g\0H\0h\0H\0h\0I\0i\0I\0i\0I\0i\0I\0i\0I\0i\0IJijJ\0j\0K\0k\0k\0L\0l\0L\0l\0L\0l\0L\0l\0L\0l\0N\0n\0N\0n\0N\0n\0n\0N\0n\0O\0o\0O\0o\0O\0o\0OEoeR\0r\0R\0r\0R\0r\0S\0s\0S\0s\0S\0s\0S\0s\0T\0t\0T\0t\0T\0t\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0W\0w\0Y\0y\0Y\0Z\0z\0Z\0z\0Z\0z\0s\0b\0B\0\0\0\0\0\0\0\0\0\0\0C\0c\0\0\0D\0\0\0\0\0\0\0\0\0E\0\0\0F\0f\0G\0\0\0\0\0\0\0I\0K\0k\0l\0\0\0\0\0N\0n\0\0\0O\0o\0\0\0\0\0P\0p\0\0\0\0\0\0\0\0\0\0\0t\0T\0t\0T\0U\0u\0\0\0V\0Y\0y\0Z\0z\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0DZDzdzLJLjljNJNjnjA\0a\0I\0i\0O\0o\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0e\0A\0a\0A\0a\0AEaeG\0g\0G\0g\0K\0k\0O\0o\0O\0o\0\0\0\0\0j\0DZDzdzG\0g\0\0\0\0\0N\0n\0A\0a\0AEaeO\0o\0A\0a\0A\0a\0E\0e\0E\0e\0I\0i\0I\0i\0O\0o\0O\0o\0R\0r\0R\0r\0U\0u\0U\0u\0S\0s\0T\0t\0\0\0\0\0H\0h\0\0\0d\0\0\0\0\0\0\0\0\0A\0a\0E\0e\0O\0o\0O\0o\0O\0o\0O\0o\0Y\0y\0l\0n\0t\0j\0dbqpA\0C\0c\0L\0T\0s\0z\0\0\0\0\0B\0U\0\0\0E\0e\0J\0j\0\0\0\0\0R\0r\0Y\0y\0";      // U+0100..U+024F
static const char LAT_VIET[] = "A\0a\0B\0b\0B\0b\0B\0b\0C\0c\0D\0d\0D\0d\0D\0d\0D\0d\0D\0d\0E\0e\0E\0e\0E\0e\0E\0e\0E\0e\0F\0f\0G\0g\0H\0h\0H\0h\0H\0h\0H\0h\0H\0h\0I\0i\0I\0i\0K\0k\0K\0k\0K\0k\0L\0l\0L\0l\0L\0l\0L\0l\0M\0m\0M\0m\0M\0m\0N\0n\0N\0n\0N\0n\0N\0n\0O\0o\0O\0o\0O\0o\0O\0o\0P\0p\0P\0p\0R\0r\0R\0r\0R\0r\0R\0r\0S\0s\0S\0s\0S\0s\0S\0s\0S\0s\0T\0t\0T\0t\0T\0t\0T\0t\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0V\0v\0V\0v\0W\0w\0W\0w\0W\0w\0W\0w\0W\0w\0X\0x\0X\0x\0Y\0y\0Z\0z\0Z\0z\0Z\0z\0h\0t\0w\0y\0\0\0\0\0\0\0\0\0SS\0\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0A\0a\0E\0e\0E\0e\0E\0e\0E\0e\0E\0e\0E\0e\0E\0e\0E\0e\0I\0i\0I\0i\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0O\0o\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0U\0u\0Y\0y\0Y\0y\0Y\0y\0Y\0y\0\0\0\0\0\0\0\0\0\0\0\0\0";     // U+1E00..U+1EFF
// --- end generated

// Reads one code point. Returns bytes used (>= 1). Broken sequences give cp = 0xFFFD and use one byte.
inline size_t decode(const uint8_t *s, size_t n, uint32_t &cp) {
  uint8_t c = s[0];
  if (c < 0x80) { cp = c; return 1; }
  int need = (c >= 0xC2 && c <= 0xDF) ? 1 : (c >= 0xE0 && c <= 0xEF) ? 2 : (c >= 0xF0 && c <= 0xF4) ? 3 : 0;
  if (!need || (size_t)need >= n) { cp = 0xFFFD; return 1; }
  uint32_t v = need == 1 ? (c & 0x1F) : need == 2 ? (c & 0x0F) : (c & 0x07);
  for (int i = 1; i <= need; i++) { if ((s[i] & 0xC0) != 0x80) { cp = 0xFFFD; return 1; } v = (v << 6) | (s[i] & 0x3F); }
  static const uint32_t minFor[4] = {0, 0x80, 0x800, 0x10000};
  if (v < minFor[need] || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) { cp = 0xFFFD; return 1; }
  cp = v; return (size_t)need + 1;
}

// What to draw for one code point: up to 3 bytes, 0-terminated. Empty = draw nothing.
inline const char *glyphs(uint32_t cp, char buf[4]) {
  buf[0] = buf[1] = buf[2] = buf[3] = 0;
  if (cp == '\n') { buf[0] = '\n'; return buf; }
  if (cp == '\t') { buf[0] = ' '; return buf; }
  if (cp == 1 || cp == 3 || cp == 14) { buf[0] = (char)cp; return buf; }   // the font's smiley, heart and note: what clean() itself
                                                                         // makes, so a saved message survives being cleaned again
  if (cp < 0x20 || cp == 0x7F) return buf;
  if (cp < 0x7F) { buf[0] = (char)cp; return buf; }
  if (cp < 0xA0) return buf;
  if (cp <= 0xFF) {                                      // Latin-1: accents come off, the letter stays
    static const char *L = " !c#$Y|S\"Ca\"--R-*+23'uP.,1o\"   ?AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    char g = L[cp - 0xA0];
    if (cp == 0xAD) return buf;                          // soft hyphen
    if (cp >= 0xBC && cp <= 0xBE) { buf[0] = cp == 0xBE ? '3' : '1'; buf[1] = '/'; buf[2] = cp == 0xBD ? '2' : '4'; return buf; }   // 1/4 1/2 3/4
    if (cp == 0xB0) { buf[0] = 'o'; return buf; }        // degree sign: 20oC
    if (cp == 0xA1 || cp == 0xBF) return buf;            // Spanish opening marks
    if (cp == 0xDF) { buf[0] = buf[1] = 's'; return buf; }
    if (cp == 0xC6) { buf[0] = 'A'; buf[1] = 'E'; return buf; }
    if (cp == 0xE6) { buf[0] = 'a'; buf[1] = 'e'; return buf; }
    if (cp == 0xDE) { buf[0] = 'T'; buf[1] = 'h'; return buf; }
    if (cp == 0xFE) { buf[0] = 't'; buf[1] = 'h'; return buf; }
    if (cp == 0xA3) { buf[0] = 'L'; return buf; }        // pound sign
    buf[0] = g; return buf;
  }
  if (cp == 0x2018 || cp == 0x2019 || cp == 0x201A || cp == 0x201B || cp == 0x2032 || cp == 0x02BC || cp == 0x00B4 || cp == 0x02B9) { buf[0] = '\''; return buf; }
  if (cp == 0x201C || cp == 0x201D || cp == 0x201E || cp == 0x201F || cp == 0x2033) { buf[0] = '"'; return buf; }
  if ((cp >= 0x2010 && cp <= 0x2015) || cp == 0x2212) { buf[0] = '-'; return buf; }
  if (cp == 0x2026) { buf[0] = buf[1] = buf[2] = '.'; return buf; }
  if (cp == 0x2022 || cp == 0x2605 || cp == 0x2606 || cp == 0x2B50 || cp == 0x2728 || cp == 0x1F31F) { buf[0] = '*'; return buf; }
  if ((cp >= 0x2000 && cp <= 0x200A) || cp == 0x202F || cp == 0x205F || cp == 0x3000) { buf[0] = ' '; return buf; }
  if (cp == 0x2028 || cp == 0x2029) { buf[0] = '\n'; return buf; }
  // hearts -> the font's heart (character 3)
  if (cp == 0x2764 || cp == 0x2665 || cp == 0x2661 || cp == 0x2763 || (cp >= 0x1F493 && cp <= 0x1F49F && cp != 0x1F494) || cp == 0x1F5A4 || cp == 0x1F90D || cp == 0x1F90E ||
      cp == 0x1F9E1 || (cp >= 0x1FA75 && cp <= 0x1FA77) || cp == 0x1FAF6) { buf[0] = 3; return buf; }
  // plainly happy faces -> the font's smiley (character 1). Other faces are dropped rather than turned into a smile.
  if (cp == 0x263A || (cp >= 0x1F600 && cp <= 0x1F60F && cp != 0x1F608 && cp != 0x1F60F) || cp == 0x1F642 || cp == 0x1F970 || cp == 0x1F917 || cp == 0x1F618 || cp == 0x1F61A || cp == 0x1F619 || cp == 0x1F617) { buf[0] = 1; return buf; }
  if (cp == 0x266A || cp == 0x266B || cp == 0x1F3B5 || cp == 0x1F3B6) { buf[0] = 14; return buf; }
  if (cp == 0x20AC) { buf[0] = 'E'; buf[1] = 'U'; buf[2] = 'R'; return buf; }
  if (cp == 0x0259) { buf[0] = 'e'; return buf; }        // schwa, Azerbaijani (capital is in the table)
  if (cp >= 0x100 && cp <= 0x24F) { buf[0] = LAT_EXT[(cp - 0x100) * 2]; buf[1] = LAT_EXT[(cp - 0x100) * 2 + 1]; return buf; }      // Polish, Czech, Turkish, Romanian...
  if (cp >= 0x1E00 && cp <= 0x1EFF) { buf[0] = LAT_VIET[(cp - 0x1E00) * 2]; buf[1] = LAT_VIET[(cp - 0x1E00) * 2 + 1]; return buf; }  // Vietnamese and others
  return buf;                                            // everything else (other emoji, joiners, skin tones, other scripts): nothing
}

// Cleans `in` (length n) into `out` (capacity cap, including the final 0). Never writes more than maxChars characters.
// Runs of spaces left behind by dropped symbols are squeezed to one, and spaces at both ends go. Returns the length written.
inline size_t clean(const char *in, size_t n, char *out, size_t cap, size_t maxChars) {
  size_t o = 0, i = 0; char g[4];
  if (!cap) return 0;
  while (i < n && in[i]) {
    uint32_t cp; i += decode((const uint8_t *)in + i, n - i, cp);
    const char *p = glyphs(cp, g);
    size_t len = 0; while (p[len]) len++;
    if (!len) continue;
    if (o + len > maxChars || o + len >= cap) break;
    for (size_t k = 0; k < len; k++) {
      char c = p[k];
      if (c == ' ' && (o == 0 || out[o - 1] == ' ' || out[o - 1] == '\n')) continue;
      if (k == 0 && len == 3 && p[1] == '/' && o > 0 && out[o - 1] >= '0' && out[o - 1] <= '9' && o + 4 <= maxChars && o + 4 < cap) out[o++] = ' ';   // 1 1/2, not 11/2
      if (c == '\n' && (o == 0 || (o > 1 && out[o - 1] == '\n' && out[o - 2] == '\n'))) continue;   // keeps one empty line between paragraphs
      if (c == '\n' && o > 0 && out[o - 1] == ' ') o--;
      out[o++] = c;
    }
  }
  while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '\n')) o--;
  out[o] = 0;
  return o;
}

// Host names and other things that go into the status report: letters, digits, dot, dash only.
inline size_t hostOnly(const char *in, char *out, size_t cap) {
  size_t o = 0;
  for (size_t i = 0; in[i] && o + 1 < cap; i++) {
    char c = in[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-') out[o++] = c;
  }
  out[o] = 0; return o;
}

}  // namespace textclean
