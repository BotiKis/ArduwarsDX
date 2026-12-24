#pragma once
// The start screen, the menu screen and the results, after Title.h of the FX game, on 128 rows. Stand-in pictures and layout.
// B confirms, A goes back.

// The menu, the map picker and the results: finished screens on the card (spikes/menu/bake.py), 8 rows a block. Only the results draw a box on theirs.
constexpr uint8_t ResultTop = 60;   // the heading sits on the edge of their box
enum : uint8_t { HeadVictory, HeadDefeat, HeadDraw };

// The end of a match: VICTORY on a white strip across, under it the share of units and buildings, the bars in the armies' colors.
static void resultBox() {   // the words and the strip are in the picture: here come the numbers and the bars
  int n[2][2] = { { match.unitCount[0], match.unitCount[1] }, { 0, 0 } };
  for (int i = 0; i < buildingCount; i++) { int o = ownerOf(i); if (o) n[1][o - 1]++; }
  film(ResultFilm + (winner - 1 + (match.aiSide == NoAI ? 0 : 3)) * 27 + ((match.day > 9) + (match.day > 99)) * 9, 60, 68);
  printRight(WIDTH - 4, 70, match.day);
  textBold = textWhite = true;
  for (int j = 0; j < 2; j++) {
    const int y = 97 + 14 * j, sum = n[j][0] + n[j][1], k = 5 + (sum ? 118 * n[j][0] / sum : 59);
    printNumber(5, y, n[j][0]);
    printRight(WIDTH - 4, y, n[j][1]);
    fillRect(5, y + 9, max(k - 6, 0), 3, 14);
    fillRect(k + 1, y + 9, max(122 - k, 0), 3, 15);
  }
  textBold = textWhite = false;
}
static __attribute__((noinline)) void menuRows(int y0, int y1, int x1 = WIDTH) {   // x1: up to this column, without the box
  gfx_wait();
  setClip(0, y0, x1, y1);
  if (clipY0 < clipY1) {
    screenRows(list.screen + list.pin * 16, 0, WIDTH);   // the results: a screen per step of Mira's slide
    if (scene == AWScene::Menu && x1 == WIDTH) resultBox();
  }
  noClip();
  none(over);
}
static void drawMenu() { AWRect o = over; menuRows(o.y0, some(o) ? o.y1 : o.y0); }   // behind a list: what it covered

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

// The main menu: CONTINUE (only with a saved battle), STORY, VS AI, VS PLAYER, SOUND, CREDITS as strips over the chosen one's picture, each with its own colors.
// Another entry: a black slant runs up or down over the picture, behind it comes the next one. The strips answer at once.
enum : uint8_t { TileContinue, TileStory, TileAI, TilePlayer, TileSound, TileCredits };
static uint8_t tileMenu(int chosen, bool saved) {   // the chosen entry on B, 255 on A
  // Films: for every entry 64 pictures round and round, 4 it goes with (DOWN), 4 (UP), 5 it comes with (DOWN), 5 (UP). The strips are in them.
  menuBegin(AWScene::Tiles);
  int seen = chosen, colors = -1, at = 0;
  const int state = (saved + (storyWon & SoundOff ? 2 : 0)) * 6;
  while (true) {
    gfx_wait();
    if (colors != seen) newColors(colors = seen);
    film(MenuFilm + ((state + seen) * 82 + at) * 16, 0, HEIGHT);
    none(over);
    nextPicture();
    at++;
    if (at == 68 || at == 72) { at = at == 68 ? 72 : 77; seen = chosen; }
    else if (at == 64 || at == 77 || at == 82) at = 0;
    if (confirmed()) return chosen;
    if (backed()) return 255;
    if (!justPressed(UP_BUTTON | DOWN_BUTTON)) continue;
    seen = chosen;   // also in the middle of a change: from the entry that was coming
    at = justPressed(UP_BUTTON) ? 68 : 64;
    do chosen = stepChoice(chosen, 6); while (!chosen && !saved);
  }
}

// The map picker: a dial with all maps, 4 screens from one to the next. Up and down turn it, held it goes on. Left and right: the next category.
static uint8_t pickMap(bool ai) {   // the map, 255 on A
  menuBegin(AWScene::Picker);
  newColors(ai ? ColorsPicker : ColorsPickerBlue);
  list.screen = 0;
  int at = 0, to = 0, held = 0;   // the screen, the one to go to, pictures UP or DOWN is held
  while (true) {
    list.screen = DialStrip + at * 16;
    menuRows(0, 88);
    film(PickFilm + (at * 64 + tick()) * 3, 88, 24);   // the lines move
    menuRows(112, HEIGHT);
    nextPicture();
    if (backed()) return 255;
    uint32_t place = pickMaps + to / 4 * 3;
    if (confirmed()) return cardPeek(place);
    if (at != to) at = (at + (uint8_t(to - at + PickCount * 4) % (PickCount * 4) < PickCount * 2 ? 1 : PickCount * 4 - 1)) % (PickCount * 4);
    uint8_t b = buttonsNow;
    held = b & (UP_BUTTON | DOWN_BUTTON) ? held + 1 : 0;
    if (held == 1 || held > 15) {
      if (held > 15) held -= 5;
      to = (to + (b & DOWN_BUTTON ? 4 : PickCount * 4 - 4)) % (PickCount * 4);
    }
    if (justPressed(LEFT_BUTTON)) at = to = cardPeek(place + 1) * 4;
    if (justPressed(RIGHT_BUTTON)) at = to = cardPeek(place + 2) * 4;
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
static void titleRows(int y0, int y1, uint16_t picture, int drift) {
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
    int chosen = saved ? TileContinue : TileStory;
    while (true) {
      if (!back) {
        playTheme(ThemeMenu);
        chosen = tileMenu(chosen, saved);
        if (chosen == 255) break;
        if (chosen == TileContinue) return Continue;
        randomState += pictureCount;
      }
      if (chosen == TileSound) { storyWon ^= SoundOff; if (!saved) match.day = 0; saveMatch(); }
      if (chosen == TileCredits) { playTheme(ThemeScene4); playScene(TX(storyCredits)); }   // the story's credits roll, A held speeds it up, B leaves
      if (chosen > TilePlayer) continue;
      if (saved) {   // asked over the bare picture
        list.screen = EntryStrip + chosen * 16;
        menuRows(0, HEIGHT);
        if (showBox(TX(LOCA_giveUpBattle), noYes, 3) != 1) continue;
      }   // a new match takes the save's place
      if (chosen == TileStory) {
        int m = storyScreens(back);
        back = false;
        if (m != Continue) return m;
        continue;
      }
      uint8_t map = pickMap(chosen == TileAI);
      if (map != 255) return map | (chosen == TileAI ? VsAI : 0);
    }
  }
}

// The end of a match: Mira slides in under VICTORY, DEFEAT or DRAW, a box with the numbers. B or A goes on.
static void results() {
  bool hotSeat = match.aiSide == NoAI, won = winner == viewer + 1;
  menuBegin(AWScene::Menu);
  list.pin = MiraSteps - 1;
  list.heading = winner == 3 ? HeadDraw : hotSeat || won ? HeadVictory : HeadDefeat;
  newColors(list.heading == HeadDefeat ? ColorsLost : ColorsWon);
  list.screen = MiraStrip + (list.heading == HeadDefeat ? MiraSteps * 16 : 0);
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
