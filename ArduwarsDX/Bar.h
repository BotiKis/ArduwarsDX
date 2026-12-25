#pragma once
// The top bar: slanted strips over the map in its top corners. The day, under it the units that can still act (none: no strip) or
// ENEMY TURN, on the right the cash. In the colors of the side they tell about, the AI's while it plays (user, 2026-12-24).
// They are never in the screen buffer: each row gets them on its way to the screen (barLine). The map under them stays whole,
// so it scrolls as if they were not there.
constexpr int BarDay = 16, BarH = 28;   // the rows of the upper strips, and down to where the lower one reaches, with their black lines
struct AWBar {
  uint32_t upper[11][4], lower[9][2];   // the pixels of the letters, a bit each. upper: row 1 (a bright line), then rows 4 to 13 (the last one a line again). lower: rows 18 to 26
  uint8_t day, units, cash;             // where the strips end in their first row, after the black line. units 0: no strip. cash: where it starts
  uint8_t side;
};
static AWBar bar;
static volatile bool barOn;   // the picture being sent has it

// The strip in a row of the screen: 6 pixels of its end at x, all before them (right: after them) in one color.
static inline __attribute__((always_inline)) void barStrip(uint32_t *w, int x, uint32_t fill, uint32_t end, bool right) {
  int at = right ? x + 6 : x, i = at >> 3, s = (at & 7) * 4;
  uint32_t m = (1u << s) - 1;
  if (right) { m = ~m; if (i < 16) w[i] = (w[i] & ~m) | (fill & m); while (++i < 16) w[i] = fill; }
  else { w[i] = (w[i] & ~m) | (fill & m); while (i) w[--i] = fill; }
  i = x >> 3; s = (x & 7) * 4;
  w[i] = (w[i] & ~(0xFFFFFFu << s)) | end << s;
  if (s > 8) w[i + 1] = (w[i + 1] & ~(0xFFFFFFu >> (32 - s))) | end >> (32 - s);
}
// Row y of the screen, from `from`, with its part of the strips into w. Every 2 rows they lean 1 pixel to the left. Takes about 30 us.
static __attribute__((noinline, optimize("O2"))) void barLine(int y, const uint32_t *from, uint32_t *w) {
  for (int i = 0; i < 16; i++) w[i] = from[i];
  // the strip, its letters, its edge and lines, the units' strip, its letters. Numbers of the map's colors:
  // Aldren light steel with white and steel, the enemy dark gray with red and black
  static const uint32_t looks[2][5] = { { 0xEEEEEEEE, 0, 0x99999999, 0x66666666, 0x99999999 }, { 0x88888888, 0x99999999, 0xFFFFFFFF, 0, 0x99999999 } };
  const uint32_t *look = looks[bar.side], *bits = 0;
  uint32_t color = 0;
  int words = 4;
  if (y < BarDay) {
    bool line = y == BarDay - 1;
    uint32_t fill = line ? 0 : look[0], edge = line ? 0 : look[2];
    barStrip(w, bar.day - 6 - (y >> 1), fill, edge & 0xFFFFF, false);
    barStrip(w, bar.cash - (y >> 1), fill, edge & 0xFFFFF0, true);
    if (y == 1 || (y > 3 && y < 14)) bits = bar.upper[y == 1 ? 0 : y - 3];
    color = look[y > 3 && y < 13 ? 1 : 2];
  } else if (bar.units) {
    int j = y - BarDay;
    uint32_t fill = y == BarH - 1 ? 0 : look[3];
    barStrip(w, bar.units - 6 - (j >> 1), fill, fill & 0xFFFFF, false);
    if (unsigned(j - 2) < 9) bits = bar.lower[j - 2];
    color = look[4];
    words = 2;
  }
  if (!bits) return;
  for (; words; words--) {
    uint32_t b = *bits++;
    for (int i = 0; i < 4; i++, b >>= 8, w++) {
      uint32_t m = b & 255;
      if (!m) continue;
      m = (m | m << 12) & 0x000F000F;   // a bit becomes 4
      m = (m | m << 6) & 0x03030303;
      m = ((m | m << 3) & 0x11111111) * 15;
      *w = (*w & ~m) | (color & m);
    }
  }
}
