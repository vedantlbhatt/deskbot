bool quietAt(int nowMin, int from, int to) {       // from == to or either unset = never. Handles a span across midnight.
  if (nowMin < 0 || from < 0 || to < 0 || from == to) return false;
  return from < to ? (nowMin >= from && nowMin < to) : (nowMin >= from || nowMin < to);
}
