#pragma once
// The strip look: every strip, band and hint is a finished picture on the card, with its words and its moving lines (64 pictures, then again).
// They come finished in tools/standin/menus.xz (tools/menupics.py), dxcard.py puts them on the card.
constexpr int PickH = 23, RestH = 13, StampWide = 48, BandH = 50;
static int tick() { return pictureCount & 63; }
static bool army() { return scene < AWScene::Story && match.side; }   // red strips: army 2 on the map
static uint8_t accent() { return 14 + match.side; }
// A picture 96 wide on the card, 10 rows a block. Color 13 is see-through, x is even. Inside the clip's rows.
static __attribute__((noinline)) void stamp(int n, int x, int y, int h) {
  x >>= 1;
  const int from = max(0, -x), to = min(StampWide, 64 - x);
  for (int j = max(0, clipY0 - y); j < h && y + j < clipY1; j++) {
    const uint8_t *row = cardBlock(BakeBlock + n + j / 10) + j % 10 * StampWide;
    uint8_t *p = (uint8_t *)gfx_fb + (y + j) * GFX_FB_STRIDE + x;
    for (int i = from; i < to; i++) {
      const int v = row[i];
      if (v == 0xDD) continue;
      if ((v & 15) == 13) p[i] = (p[i] & 15) | (v & 240);
      else if (v >> 4 == 13) p[i] = (p[i] & 240) | (v & 15);
      else p[i] = v;
    }
  }
}
// Rows as wide as the screen, 8 a block
static __attribute__((noinline)) void film(int n, int y, int h) {
  for (int j = 0; j < h; j++) memcpy((uint8_t *)gfx_fb + (y + j) * GFX_FB_STRIDE, cardBlock(BakeBlock + n + j / 8) + j % 8 * 64, 64);
}
static int textPlace(AWText text) { return ((const uint16_t *)cardBlock(BakeBlock + TextIndex + text / 256))[text % 256]; }
static int label(AWText text) { return LabelStamp + textPlace(text) + (scene == AWScene::Story ? 2 : army()) * LabelLook; }   // the resting strip, 2 blocks, then the chosen one
constexpr int LabelSize = 194;

// A list of strips, a title over it if there is one. x is odd, the stamps begin 3 columns further left
struct AWStrips {
  int text[8], count, chosen, x, title;
  void add(int s) { text[count++] = s; }
  int height() const { return (count - 1) * 14 + 24 + (title ? 16 : 0); }
  void draw(int y) const {
    y--;
    if (title) { stamp(title, 32, y, 15); y += 16; }
    for (int i = 0; i < count; i++) {
      const bool on = i == chosen;
      stamp(text[i] + (on ? 2 + tick() * 3 : 0), x - 3, y, on ? PickH : RestH);
      y += on ? 24 : 14;
    }
  }
};
// Who leads the side whose turn comes and what the band says, a place in TurnFilm: Mira PLAYER 1, Mira YOUR TURN, Branka PLAYER 2, then ENEMY TURN with
// Branka, Vree, Nil and Noll, Orm, Sable and the machine of VS AI. In the story the one the mission is against.
static int leader() {
  static const uint8_t foes[] = { 3, 3, 4, 3, 4, 4, 4, 4, 6, 5, 7, 5, 7, 6, 6 };
  if (match.aiSide == NoAI) return match.side * 2;
  return !match.side ? 1 : match.mission ? foes[match.mission - 1] : 8;
}
