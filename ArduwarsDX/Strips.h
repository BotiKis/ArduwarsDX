#pragma once
// The strip look: every strip, band and hint is a finished picture on the card, with its words and its moving lines (64 pictures, then again).
// They come finished in tools/standin/menus.xz (tools/menupics.py), dxcard.py puts them on the card.
constexpr int PickH = 23, RestH = 13, StampWide = 48, BandH = 50;
static int tick() { return pictureCount & 63; }
static bool army() { return scene < AWScene::Story && match.side; }   // red strips: army 2 on the map
ROOM(always, stampRow) static void stampRow(uint8_t *p, const uint8_t *row, const uint8_t *end) {
  for (; row != end; p++) {
    const int v = *row++;
    if ((v & 15) == 13) { if (v != 0xDD) *p = (*p & 15) | (v & 240); }
    else if (v >> 4 == 13) *p = (*p & 240) | (v & 15);
    else *p = v;
  }
}
// A picture 96 wide on the card, 10 rows a block. Color 13 is see-through, x is even. Inside the clip's rows.
static __attribute__((noinline)) void stamp(int n, int x, int y, int h) {
  AWPicture picture;
  x >>= 1;
  const int from = max(0, clipX0 / 2 - x), to = min(StampWide, 64 - x);   // clipX0: the charge's rings end in the middle of the battle
  if (from >= to) return;
  for (int j = max(0, clipY0 - y); j < h && y + j < clipY1; j++) {
    const uint8_t *row = picture.block(BakeBlock + n + j / 10) + j % 10 * StampWide;
    stampRow(gfx_fb + (y + j) * GFX_FB_STRIDE + x + from, row + from, row + to);
  }
}
// A hint in the lower right corner, a button and what it does: number i of the hints from n on, 64 steps each
constexpr int HintTop = HEIGHT - 16;
enum : uint8_t { PromptNext, PromptStart, PromptReplay, PromptSkip, PromptSkipGray, PromptNext2 };   // of PromptStamp (tools/prompts.py)
static __attribute__((noinline)) void hint(int n, int i) { hinted = true; stamp(n + (i * 64 + tick()) * 2, 32, HintTop, 16); }
// Rows as wide as the screen, 8 a block
static __attribute__((noinline)) void film(int n, int y, int h) { rowsAt(BakeBlock + n, y, h, 0, 64); }
static int textPlace(AWText text) { AWPicture list; return ((const uint16_t *)list.block(BakeBlock + TextIndex + text / 256))[text % 256]; }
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
// The band of a turn in the story, a place in TurnFilm: Mira YOUR TURN, then ENEMY TURN with Branka, Vree, Nil and Noll, Orm or Sable, the one the mission
// is against. Sides with a character show that one instead (Leads.h).
constexpr uint8_t Foes[] = { Branka, Branka, Vree, Branka, Branka, Vree, Vree, Vree, Vree, Orm, Twins, Sable, Twins, Sable, Orm, Orm };
// The main characters of the missions: the player has their skill. From FoeSkills on the enemy has one too. The scenes tell it (story.txt).
constexpr uint8_t Heroes[] = { NoLead, NoLead, Pip, Mira, Mira, Mira, Pip, Branka, Branka, Mira, Pip, Branka, Tomas, Branka, Mira, Mira };
constexpr int FoeSkills = 10;
static __attribute__((noinline)) int leader() { return match.side ? Foes[match.mission - 1] : Mira; }
