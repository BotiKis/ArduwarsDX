#pragma once
// The top bar: slanted strips over the map in its top corners. The day, under it the units that can still act (none: no strip) or
// ENEMY TURN, on the right the cash, under it the charge of the skill. In the colors of the side they tell about, the AI's while it plays (user, 2026-12-24).
// They stand in the screen buffer: the map leaves their place alone (barEdge in MapDraw.h) and they are painted only when they changed or something covered them.
constexpr int BarDay = 16, BarH = 28;   // the rows of the upper strips, and down to where the lower one reaches, with their black lines
constexpr int HeadCount = 84;   // the pictures of the shop's head for one army: 7 groups, 2 ways, 6 steps
constexpr uint8_t FullCharge = 240;   // the bar shows it as 6 steps and fills them in finer parts
struct AWBar {
  uint8_t day, units, cash;             // where the strips end in their first row, after the black line. units 0: no strip. cash: where it starts
  uint8_t charge;                       // of the skill, 255: no strip
  uint8_t head;                         // of the shop, over the left strips: 1 + its picture (HeadStamp), 0 none. Then there is no charge either
};
static AWBar bar;
static bool barDrawn;   // it stands in the screen buffer as it should be. False when units, owners or money change, or something covered it
static volatile uint8_t shut;   // the wipe: so many rows at the top and the bottom go out black
// While an ultimate is on, lines in its character's color race up both sides of the map (user, 2026-12-25), on their way to the screen as the bar.
// Rows below the bar go out by interrupt, 64 us each, and the conversion takes 50. So: only the outer 8 columns, a word on each side, worked out once
// for 2 rows, all that a whole picture shares in lineStart (spikes/characters/test/tear.sh checks it).
static volatile uint8_t lineSide, lineEnd = 128;   // whose colors: 1 or 2, 0 no lines. The row where they end: a hint is there
struct AWLine { uint32_t left, right; uint8_t start, length, speed, dim; };   // its columns, a digit each
static const AWLine sideLine[] = {
  { 0x000000FF, 0xFF000000, 10, 26, 4, 0 }, { 0x00000FF0, 0x0FF00000, 44, 12, 2, 0 }, { 0x000000FF, 0xFF000000, 74, 18, 4, 0 },
  { 0x0000FF00, 0x00FF0000, 98, 24, 2, 0 }, { 0x00F00000, 0x00000F00, 114, 22, 2, 0 }, { 0x0F000000, 0x000000F0, 30, 20, 2, 1 }, { 0xF0000000, 0x0000000F, 4, 26, 2, 1 } };
constexpr int LineCount = sizeof sideLine / sizeof *sideLine;
static uint8_t lineStart[LineCount];
static __attribute__((noinline)) void stepLines() { for (int i = 0; i < LineCount; i++) lineStart[i] += sideLine[i].speed; }   // 256 is twice the way round
static __attribute__((noinline)) void sideLines(int y, uint32_t *w) {   // right into the row. The caller puts w[0] and w[15] back
  static uint32_t on[2], ink[2];   // the pixels of the lines and their colors, for this row and the next one
  if (!(y & 1)) {
    uint32_t a = 0, b = 0, inkA = 0, inkB = 0;
    const uint8_t *at = lineStart;
    for (const AWLine *l = sideLine; l < sideLine + LineCount; l++) {
      const int k = y + *at++ - l->start, n = l->length;
      const int i = k & 127, j = (k + 56) & 127;
      if (i < n) { a |= l->left; inkA = (inkA & ~l->left) | (l->left & (i < 6 ? 0x99999999 : (l->dim ? 0x55555555 : 0xDDDDDDDD) + 0x11111111 * lineSide)); }
      if (j < n) { b |= l->right; inkB = (inkB & ~l->right) | (l->right & (j < 6 ? 0x99999999 : (l->dim ? 0x55555555 : 0xDDDDDDDD) + 0x11111111 * lineSide)); }
    }
    on[0] = a; on[1] = b; ink[0] = inkA; ink[1] = inkB;
  }
  w[0] = (w[0] & ~on[0]) | ink[0];
  w[15] = (w[15] & ~on[1]) | ink[1];
}
static bool lineRow(int y) { return lineSide && y >= BarH && y < lineEnd; }

// The strip in a row of the screen: 6 pixels of its end at x, all before them (right: after them) in one color.
static __attribute__((noinline)) void barStrip(uint32_t *w, int x, uint32_t fill, uint32_t end, bool right) {
  int at = right ? x + 6 : x, i = at >> 3, s = (at & 7) * 4;
  uint32_t m = (1u << s) - 1;
  if (right) { m = ~m; if (i < 16) w[i] = (w[i] & ~m) | (fill & m); while (++i < 16) w[i] = fill; }
  else { w[i] = (w[i] & ~m) | (fill & m); while (i) w[--i] = fill; }
  i = x >> 3; s = (x & 7) * 4;
  w[i] = (w[i] & ~(0xFFFFFFu << s)) | end << s;
  if (s > 8) w[i + 1] = (w[i + 1] & ~(0xFFFFFFu >> (32 - s))) | end >> (32 - s);
}
static __attribute__((noinline)) uint32_t spread(uint32_t m) {   // 8 bits, each becomes 4
  m = (m | m << 12) & 0x000F000F;
  m = (m | m << 6) & 0x03030303;
  return ((m | m << 3) & 0x11111111) * 15;
}
// The bits of a word onto the row at w, 32 pixels, in one color.
static __attribute__((noinline)) void barBits(uint32_t *w, uint32_t bits, int color) {
  for (; bits; bits >>= 8, w++) { const uint32_t m = spread(bits & 255); *w = (*w & ~m) | (color * 0x11111111u & m); }
}
