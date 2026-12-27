int orbX = 0, orbY = 0;
bool orbitStep(uint32_t now) {                    // true when the position changed
  static const int8_t P[8][2] = {{0, 0}, {3, 0}, {3, 3}, {0, 3}, {-3, 3}, {-3, 0}, {-3, -3}, {0, -3}};
  static uint32_t lastAt = 0; static uint8_t i = 0;
  if (now - lastAt < 120000UL) return false;
  lastAt = now; i = (i + 1) & 7; orbX = P[i][0]; orbY = P[i][1]; return true;
}
