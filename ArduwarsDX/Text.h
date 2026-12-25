#pragma once
// The letters come from the SD card (boxFont, tools/boxfont.py): 16 bytes each, how far the next one is, then 9 rows of 8 pixels.
// Capitals are 7 rows high, 2 more hang below the line. The ^ is a pawn: the top bar's mark for units that can still act.
constexpr uint8_t Pine = 3, Line = 10, Green = 11, Moss = 2, Blue = 4, LetterH = 9, SmallDigits = 223;   // SmallDigits + 1 to 9: the health badge
uint8_t printY;
bool textBold;
uint8_t printGray;   // the letters' color, black by default. textWhite goes over it
static __attribute__((noinline)) const uint8_t *letter(uint8_t c) {
  if (textBold && c >= 32) c += 96;
  return cached(DataTag | (boxFont / WindowSize + (c >> 3))) + (c & 7) * 16;
}
// One letter at printX, printY, then printX moves on. Icons (under 32) sit a row higher and are green where letters are not white.
static __attribute__((noinline)) void printChar(char c) {
  const uint8_t *g = letter(c);
  int row = int8_t(printY), gray = textWhite ? White : printGray;
  if (uint8_t(c) < 32) { row--; if (!textWhite) gray = Green; }
  grow(over, printX, row, printX + 8, row + LetterH);
  int left = int8_t(printX), from = clipX0 - left, to = left + 8 - clipX1;   // so many pixels outside the clip rectangle
  printX += *g++;
  uint32_t inside = from > 7 || to > 7 ? 0 : ~0u;
  if (from > 0) inside &= ~0u << from * 4;
  if (to > 0) inside &= ~0u >> to * 4;
  for (int j = LetterH; j; j--, row++) {   // 8 pixels at once: a bit becomes 4
    uint32_t m = *g++, s = (left & 7) * 4;
    if (row < clipY0 || row >= clipY1) continue;
    m = (m | m << 12) & 0x000F000F;
    m = (m | m << 6) & 0x03030303;
    m = ((m | m << 3) & 0x11111111) * 15 & inside;
    uint32_t *w = (uint32_t *)(gfx_fb + row * GFX_FB_STRIDE) + (left >> 3), part = m << s, v = gray * 0x11111111u;
    if (part) *w = (*w & ~part) | (v & part);
    if (s && (part = m >> (32 - s))) w[1] = (w[1] & ~part) | (v & part);
  }
}
static void printCharAt(int x, int y, int c) { printX = x; printY = y; printChar(c); }
// A box with round corners: how much the first rows are cut on each side, 4 bits each.
static __attribute__((noinline)) void cardRect(int x, int y, int w, int h, uint32_t cuts, uint8_t gray) {
  for (int j = 0; j < h; j++) {
    int k = min(j, h - 1 - j), cut = k < 8 ? cuts >> k * 4 & 15 : 0;
    fillRect(x + cut, y + j, w - 2 * cut, 1, gray);
  }
}

// The look of every box: a white card with round corners and a black edge. tip, point: the middle of its pointer, a diamond, half of it behind the card. 0 none.
struct AWCard { int x, y, w, h, tip, point; };
static __attribute__((noinline)) void drawCard(int x, int y, int w, int h, int tip = 0, int point = 0) {
  if (tip) cardRect(tip - 5, point - 5, 11, 11, 0x12345, Black);
  cardRect(x - 1, y - 1, w + 2, h + 2, 0x11235, Black);
  cardRect(x, y, w, h, 0x1124, White);
  if (tip) cardRect(tip - 4, point - 4, 9, 9, 0x1234, White);
}
static __attribute__((noinline)) void drawCardOf(const AWCard &c) { drawCard(c.x, c.y, c.w, c.h, c.tip, c.point); }
// A disc, row by row.
static void drawDisc(int cx, int cy, int r, uint8_t gray) {
  int x = 0;
  for (int j = -r; j <= r; j++) {
    const int room = r * r + r - j * j;
    while ((x + 1) * (x + 1) <= room) x++;
    while (x * x > room) x--;
    fillRect(cx - x, cy + j, 2 * x + 1, 1, gray);
  }
}

// The health badge of a hurt unit at screen x, y: a black box of 6x8, white inside, the digit in black.
static void drawBadge(int x, int y, uint8_t health) {
  fillRect(x, y - 1, 6, 8, Black);
  fillRect(x + 1, y, 5, 7, White);
  if (x < -6 || x > WIDTH) return;
  printCharAt(x + 2, y + 1, SmallDigits + health);   // printX is read as int8_t: it may start off the left edge
}

// The card does not answer or holds no AWDATA.BIN: a white card with a black ! on it. The letters are on the card.
static void cardError() {
  if (!gfx_pal[White]) { gfx_pal[White] = 0xFFFF; gfx_setPalette(gfx_pal, 16); }   // at the start: the colors come from the card too
  noClip();
  cardRect(50, 44, 28, 40, 0x1124, Black);
  cardRect(51, 45, 26, 38, 0x113, White);
  fillRect(62, 52, 4, 14, Black);
  fillRect(62, 70, 4, 4, Black);
  gfx_flush();
  mapNew = drawAll = true;
}
