#pragma once
// The start screen, the menu screen and the results, after Title.h of the FX game, on 128 rows. Stand-in pictures and layout.
// B confirms, A goes back.

// The menu, the map picker and the results: finished screens on the card (spikes/menu/bake.py), 8 rows a block. Only the results draw a box on theirs.
constexpr uint8_t ResultTop = 64;   // the heading sits on the edge of their box
enum : uint8_t { HeadVictory, HeadDefeat, HeadDraw };

// The end of a match: both sides face each other, the winner on green, bars show the share of units and buildings.
static void resultBox() {
  drawCard({ 4, ResultTop + 10, 120, 52, 0, 0 });
  uint8_t n[2][2] = { { match.unitCount[0], match.unitCount[1] }, { 0, 0 } };
  for (int i = 0; i < buildingCount; i++) { uint8_t o = ownerOf(i); if (o) n[1][o - 1]++; }
  printGray = Pine;
  printAt(49, 84, TX(LOCA_day));
  printNumber(printX, 84, match.day);
  printGray = Black;
  for (int j = 0; j < 2; j++) {
    AWText text = j ? TX(LOCA_buildings) : TX(LOCA_units);
    int y = 97 + 14 * j, sum = n[j][0] + n[j][1], a = sum ? 104 * n[j][0] / sum : 52;
    printAt(64 - textWidth(text, 0) / 2, y, text);
    fillRect(12, y + 9, a, 3, winner == 1 ? Green : Blue);
    fillRect(12 + a, y + 9, 104 - a, 3, winner == 2 ? Green : Blue);
    fillRect(11 + a, y + 9, 2, 3, White);
  }
  for (uint8_t side = 0; side < 2; side++) {
    AWText name = sideName(side, TX(LOCA_p1), TX(LOCA_p2));
    if (name == TX(LOCA_enemy)) name = TX(LOCA_ai);
    int w = titleWidth(name) + 9, x = side ? 118 - w : 10;
    textWhite = winner == side + 1;
    textBold = true;
    if (textWhite) cardRect(x, 81, w, CardRow, 0x113, Green);
    printAt(textWhite ? x + 5 : side ? x + 8 : 12, 84, name);
    textWhite = false;
    for (uint8_t j = 0; j < 2; j++) if (side) printRight(117, 97 + 14 * j, n[j][1]); else printNumber(12, 97 + 14 * j, n[j][0]);
    textBold = false;
  }
}
static __attribute__((noinline)) void menuRows(int y0, int y1, int x1 = WIDTH) {   // x1: up to this column, without the box
  gfx_wait();
  setClip(0, y0, x1, y1);
  if (clipY0 < clipY1) {
    screenRows(list.screen + list.pin * 16, 0, WIDTH);   // the results: a screen per step of Mira's slide
    if (scene == AWScene::Menu && x1 == WIDTH) {
      resultBox();
      drawCells(24, ResultTop, 80, 16, HeadPieces + list.heading * HeadRoom, 0);
    }
  }
  noClip();
  none(over);
}
static void drawMenu() { AWRect o = over; menuRows(o.y0, some(o) ? o.y1 : o.y0); }   // behind a box: what it covered

// No map from here on: the whole pool is cache.
static void menuBegin(AWScene s) {
  enter(s);
  mapBytes = 0;
  clearCache(0);
  list.pin = 0;
}
// A finished screen, all of it, only when it is another one.
static __attribute__((noinline)) void showScreen(uint32_t n) {
  if (list.screen != n) { list.screen = n; menuRows(0, HEIGHT); }
#ifdef CHSIM
  checkScreen(HEIGHT, [] { menuRows(0, HEIGHT); });
#endif
  nextPicture();
}

// The picture tiles: CONTINUE, STORY, VS AI, VS PLAYER, SOUND, CREDITS. Where up, down, left and right lead from each, 4 bits a way.
enum : uint8_t { TileContinue, TileStory, TileAI, TilePlayer, TileSound, TileCredits };
const uint16_t tileWays[] = { 0x4411, 0x2200, 0x1135, 0x1142, 0x0053, 0x0024 };
const uint8_t wayButtons[] = { UP_BUTTON, DOWN_BUTTON, LEFT_BUTTON, RIGHT_BUTTON };
static uint8_t tileMenu(uint8_t chosen, bool saved) {   // the chosen tile on B, 255 on A
  menuBegin(AWScene::Tiles);
  list.screen = 0;
  while (true) {
    showScreen(TilesStrip + (chosen + saved * 6 + (storyWon & SoundOff ? 12 : 0)) * 16);
    if (confirmed()) return chosen;
    if (backed()) return 255;
    uint16_t ways = tileWays[chosen];
    for (uint8_t b : wayButtons) {
      if (justPressed(b)) { chosen = ways & 15; if (!chosen && !saved) chosen = TileStory; break; }
      ways >>= 4;
    }
  }
}

// The map picker: a dial with all maps, 4 screens from one to the next. Up and down turn it, held it goes on. Left and right: the next category.
static uint8_t pickMap() {   // the map, 255 on A
  menuBegin(AWScene::Picker);
  list.screen = 0;
  uint8_t at = 0, to = 0, held = 0;   // the screen, the one to go to, pictures UP or DOWN is held
  while (true) {
    showScreen(PickerStrip + at * 16);
    if (backed()) return 255;
    uint32_t place = pickMaps + to / 4 * 3;
    if (confirmed()) return fxPeek(place);
    if (at != to) at = (at + (uint8_t(to - at + PickCount * 4) % (PickCount * 4) < PickCount * 2 ? 1 : PickCount * 4 - 1)) % (PickCount * 4);
    uint8_t b = buttonsNow;
    held = b & (UP_BUTTON | DOWN_BUTTON) ? held + 1 : 0;
    if (held == 1 || held > 15) {
      if (held > 15) held -= 5;
      to = (to + (b & DOWN_BUTTON ? 4 : PickCount * 4 - 4)) % (PickCount * 4);
    }
    if (justPressed(LEFT_BUTTON)) at = to = fxPeek(place + 1) * 4;
    if (justPressed(RIGHT_BUTTON)) at = to = fxPeek(place + 2) * 4;
  }
}

// The start screen until B. The layers glide with the D-pad, each its own distance, and glide back. That is all worked out by
// tools/dxcard.py: a whole screen per place of the glide, 33 across and 11 up and down (3 MB on the card). A picture reads one of them,
// 16 blocks. The dust in front drifts over it. When only that moves, only its rows are drawn again.
constexpr int8_t FullLean = 64;
static __attribute__((noinline)) void glide(int8_t &lean, int8_t target) {
  int8_t d = (target - lean) >> 3;
  lean += d ? d : (target > lean) - (target < lean);
}
static void titleRows(int y0, int y1, uint16_t picture, uint16_t drift) {
  gfx_wait();
  setClip(0, y0, WIDTH, y1);
  screenRows(TitleStrip + picture * 16, 0, WIDTH);
  for (int i = 0; i < 5; i++)   // 5 parts of 64 columns, round and round
    drawCells((i * 64 + 320 - drift / 2) % 320 - 96, DustY, 64, DustH, DustPieces + i * DustRoom, 0);
  pressB(118);
  noClip();
}
static __attribute__((noinline)) void startScreen() {
  playTheme(ThemeMenu);
  menuBegin(AWScene::Title);
  crowded = true;
  int8_t lean = 0, leanY = 0;   // -64 to 64
  int drift = 0, held = 0, shown = 999;
  while (true) {
    uint16_t picture = ((lean + FullLean) >> 2) + (leanY + FullLean) / 12 * 33;
    if (picture != shown) titleRows(0, HEIGHT, picture, drift);
    else if (!(drift & 1)) titleRows(DustY, HEIGHT, picture, drift);
    shown = picture;
#ifdef CHSIM
    checkScreen(116, [&] { titleRows(0, HEIGHT, picture, drift & ~1); });
#endif
    nextPicture();
    uint8_t b = buttonsNow;
    glide(lean, b & RIGHT_BUTTON ? FullLean : b & LEFT_BUTTON ? -FullLean : 0);
    glide(leanY, b & DOWN_BUTTON ? FullLean : b & UP_BUTTON ? -FullLean : 0);
    if (++drift == 640) drift = 0;
    held = b == (LEFT_BUTTON | A_BUTTON) ? held + 1 : 0;
    if (held == 10 * PicturesPerSecond) { if (!loadMatch()) match.day = 0; storyWon &= SoundOff; saveMatch(); playSound(SoundDestroyed); }   // story from the beginning
    if (confirmed()) break;
  }
  crowded = false;
}

// The title screens. Returns the map picked, + VsAI against the computer, StoryMission + a mission, or Continue (the saved match).
// back: from a story mission, straight to the continent.
static uint8_t titleScreens(bool back) {
  while (true) {
    if (!back) {
      loadMatch();   // SOUND OFF counts from the first note on
      startScreen();
    }
    bool saved = !back && loadMatch() && match.day;   // a finished match is saved with day 0
    uint8_t chosen = saved ? TileContinue : TileStory;
    while (true) {
      if (!back) {
        playTheme(ThemeMenu);
        chosen = tileMenu(chosen, saved);
        if (chosen == 255) break;
        if (chosen == TileContinue) return Continue;
        randomState += pictureCount;
      }
      if (chosen == TileSound) { storyWon ^= SoundOff; if (!saved) match.day = 0; saveMatch(); }
      if (chosen == TileCredits) { playTheme(ThemeScene4); playScene(TX(storyCredits)); }   // the story's credits roll, A or B leaves
      if (chosen > TilePlayer) continue;
      if (saved && showBox(TX(LOCA_giveUpBattle), noYes, 3) != 1) continue;   // a new match takes the save's place
      if (chosen == TileStory) {
        uint8_t m = storyScreens(back);
        back = false;
        if (m != Continue) return m;
        continue;
      }
      uint8_t map = pickMap();
      if (map != 255) return map | (chosen == TileAI ? VsAI : 0);
    }
  }
}

// The end of a match: Mira slides in under VICTORY, DEFEAT or DRAW, a box with the numbers. B or A goes on.
static void results() {
  bool hotSeat = match.aiSide == NoAI, won = winner == viewer + 1;
  menuBegin(AWScene::Menu);
  list.pin = MenuSlides - 1;
  list.heading = winner == 3 ? HeadDraw : hotSeat || won ? HeadVictory : HeadDefeat;
  list.screen = MenuStrip + (list.heading == HeadDefeat ? MenuSlides * 16 : 0);
  menuRows(0, HEIGHT);
  while (true) {
#ifdef CHSIM
    if (!list.pin) checkScreen(HEIGHT, [] { menuRows(0, HEIGHT); });
#endif
    nextPicture();
    if (confirmed() || backed()) return;
    if (!list.pin) continue;
    if (--list.pin) menuRows(0, ResultTop, WIDTH - 2);   // above the box, slower at the end
    else menuRows(0, HEIGHT);
  }
}
