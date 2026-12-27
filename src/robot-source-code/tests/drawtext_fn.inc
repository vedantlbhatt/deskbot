void drawText() {
  gfx->fillScreen(0x0000);
  gfx->setTextColor(0xFFFF); gfx->setTextWrap(false);
  // pick the biggest built-in font scale that fits, wrap on spaces
  const int szMin = SCREEN_H >= 200 ? 2 : 1;
  for (int sz = SCREEN_H >= 200 ? 5 : 3; sz >= szMin; sz--) {
    int cols = (SCREEN_W - 6) / (6 * sz), rows = (SCREEN_H - 6) / (8 * sz + 4);   // 3 px spare each side for the drift
    String lines[24]; int n = 0; String cur = ""; String word = ""; bool fits = true;
    String m = message + " ";
    for (unsigned i = 0; i < m.length() && fits; i++) {
      char c = m[i];
      if (c == ' ' || c == '\n') {
        if ((int)word.length() > cols && sz > szMin) { fits = false; break; }
        while ((int)word.length() > cols) {           // smallest size and still too long (a link, "hahaha..."): split it
          if (cur.length()) { if (n >= 23) { fits = false; break; } lines[n++] = cur; cur = ""; }
          if (n >= 23) { fits = false; break; }
          lines[n++] = word.substring(0, cols); word = word.substring(cols);
        }
        if (!fits) break;
        if ((int)(cur.length() + word.length() + (cur.length() ? 1 : 0)) > cols) { if (n >= 23) { fits = false; break; } lines[n++] = cur; cur = word; }
        else cur += (cur.length() ? " " : "") + word;
        word = "";
        if (c == '\n') { if (n >= 23) { fits = false; break; } lines[n++] = cur; cur = ""; }
      } else word += c;
    }
    if (cur.length()) lines[n++] = cur;
    if (!fits || n > rows) { if (sz > szMin) continue;
      int last = min(n, rows) - 1;                  // smallest size and still too much: say so on the last line shown
      if (last >= 0) { String &L = lines[last]; if ((int)L.length() > cols - 3) L = L.substring(0, cols - 3); L += "..."; } }
    gfx->setTextSize(sz);
    int lh = 8 * sz + 4, y0 = (SCREEN_H - min(n, rows) * lh) / 2 + orbY;
    for (int i = 0; i < n && i < rows; i++) {
      gfx->setCursor((SCREEN_W - (int)lines[i].length() * 6 * sz) / 2 + orbX, y0 + i * lh);
      gfx->print(lines[i]);
    }
    return;
  }
}
