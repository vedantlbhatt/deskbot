void drawCountdown() {
  gfx->fillScreen(0x0000); gfx->setTextColor(0xFFFF);
  long d = daysLeft();
  String n = d < 0 ? String("?") : String(d), l = d == 0 ? String("today! ") + cdLabel : String(d == 1 ? "day " : "days ") + cdLabel;
  int sz = SCREEN_MONO ? 5 : 11, ls = SCREEN_MONO ? 1 : 2;
  while (sz > 1 && (int)n.length() * 6 * sz > SCREEN_W) sz--;
  int maxc = (SCREEN_W - 6) / (6 * ls); if ((int)l.length() > maxc) l = l.substring(0, maxc);
  gfx->setTextSize(sz); gfx->setCursor((SCREEN_W - (int)n.length() * 6 * sz) / 2 + sz / 2 + orbX, (SCREEN_MONO ? 4 : 40) + orbY); gfx->print(n);
  gfx->setTextSize(ls); gfx->setCursor((SCREEN_W - (int)l.length() * 6 * ls) / 2 + orbX, (SCREEN_MONO ? 52 : 160) + orbY); gfx->print(l);
}
