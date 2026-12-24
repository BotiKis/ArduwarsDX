#pragma once
// The start screen, the menu screen and the results, after Title.h of the FX game, on 128 rows. Stand-in pictures and layout.
// B confirms, A goes back.

// The menu screen: every row comes from the card again (8 rows a block), so only the rows that changed are drawn.
constexpr uint8_t MenuX = 54, MenuY = 36, MenuStep = 15, MenuRows = 6;   // the plates: left edge, first top, steps, whole rows on screen
constexpr uint8_t PinupW = 84, PinupTop = 32, ChosenOut = 6;
enum : uint8_t { HeadMenu, HeadMaps, HeadCredits, HeadVictory, HeadDefeat, HeadDraw };

static __attribute__((noinline)) bool isHeading(int8_t line) { return list.heading == HeadMaps && fxPeek(mapLines + list.at + line) == 255; }
static int8_t rowOf(int8_t line) { return line - list.top + (list.heading == HeadMaps && !isHeading(list.top)); }   // the maps: the top row holds the category
static uint8_t rowY(int8_t line) { return MenuY + MenuStep * rowOf(line); }
static void drawHeading(uint8_t y, AWText text) {   // a category of the maps: white letters on a black strip
  fillRect(42, y + 3, 82, 9, Black);
  textWhite = true;
  printAt(46, y + 5, text);
}
static __attribute__((noinline)) void menuRows(int16_t y0, int16_t y1, uint8_t x1 = WIDTH) {   // x1: up to this column, without the list
  gfx_wait();
  setClip(0, y0, x1, y1);
  if (clipY0 < clipY1) {
    screenRows(MenuStrip + (list.pinupX ? 0 : 16), 0, x1);
    if (list.pinupX) drawCells(list.pinupX, PinupTop, PinupW, 96, PinupPieces, 0);
    if (x1 < WIDTH) return noClip();
    drawCells(46, 10, 80, 16, HeadPieces + list.heading * HeadRoom, 0);
    AWText next = list.first, head = 0;
    for (uint8_t i = 0; i < list.count; i++) {
      AWText text = next;
      next += textLength(text) + 1;
      bool h = isHeading(i);
      if (h && i <= list.top) head = text;
      if (i < list.top) continue;
      int8_t row = rowOf(i);
      if (row > MenuRows) break;
      uint8_t y = MenuY + MenuStep * row;
      if (h) { drawHeading(y, text); continue; }
      if (text == TX(LOCA_soundOn) && storyWon & SoundOff) text = TX(LOCA_soundOff);
      bool chosen = i == list.chosen;
      uint8_t x = MenuX - (chosen ? list.slide : 0);
      drawCells(x, y, 80, 16, MenuPlatePieces + chosen * MenuPlateRoom, 0);
      textWhite = !chosen;
      printAt(x + 9, y + 5, text);
    }
    if (list.heading == HeadMaps) {   // the category stays while its maps scroll by, a bar shows where the cursor is
      if (head) drawHeading(MenuY, head);
      noClip();   // its mark may move outside the rows drawn again
      fillRect(126, MenuY, 2, 90, Light);
      fillRect(126, MenuY + list.chosen * 84 / (list.count - 1), 2, 6, Dark);
    }
    textWhite = false;
  }
  noClip();
  none(over);
}
static void drawMenu() { AWRect o = over; menuRows(o.y0, some(o) ? o.y1 : o.y0); }   // behind a box: what it covered

// No map from here on: the whole pool is cache.
static void menuBegin() {
  enter(AWScene::Menu);
  mapBytes = 0;
  clearCache(0);
}
// `count` texts from `first` on as a list on the menu screen. Returns the chosen line on B, -1 on A.
static __attribute__((noinline)) int8_t menu(uint8_t heading, AWText first, uint8_t count, int8_t chosen) {
  list.first = first;
  list.count = count;
  list.heading = heading;
  list.chosen = chosen;
  list.top = list.slide = 0;
  if (isHeading(chosen)) list.chosen++;
  int16_t y0 = 0, y1 = HEIGHT;   // the rows to draw again
  while (true) {
    menuRows(y0, y1);
#ifdef CHSIM
    if (!list.pinupX) checkScreen(HEIGHT, [] { menuRows(0, HEIGHT); });
#endif
    nextPicture();
    y0 = HEIGHT; y1 = 0;
    if (list.pinupX) {   // slides in beside the list, slower at the end. In its place it is part of the background
      list.pinupX = list.pinupX * 3 / 4;
      if (list.pinupX) menuRows(PinupTop, HEIGHT, 48);
      else { y0 = PinupTop; y1 = HEIGHT; }
    }
    if (confirmed()) return list.chosen;
    if (backed()) return -1;
    int8_t was = list.chosen, now = stepChoice(was, count);
    while (now != was && isHeading(now)) now = justPressed(UP_BUTTON) ? (now ? now - 1 : count - 1) : (now + 1 == count ? 0 : now + 1);
    if (list.slide < ChosenOut || now != was) { y0 = min(y0, rowY(was) - 1); y1 = max(y1, rowY(was) + 16); }
    list.slide += (ChosenOut - list.slide + 1) >> 1;
    if (now == was) continue;
    list.chosen = now;
    list.slide = 0;
    int8_t top = list.top;
    if (now < top) top = now;
    int8_t rows = MenuRows - (heading == HeadMaps);
    if (now >= top + rows) top = now - rows + 1;
    if (now == 1 && isHeading(0)) top = 0;
    if (top != list.top) { list.top = top; y0 = min(y0, MenuY - 1); y1 = HEIGHT; }
    else { y0 = min(y0, rowY(now) - 1); y1 = max(y1, rowY(now) + 16); }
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
static void titleRows(int16_t y0, int16_t y1, uint16_t picture, uint16_t drift) {
  gfx_wait();
  setClip(0, y0, WIDTH, y1);
  screenRows(TitleStrip + picture * 16, 0, WIDTH);
  for (uint8_t i = 0; i < 5; i++)   // 5 parts of 64 columns, round and round
    drawCells((i * 64 + 320 - drift / 2) % 320 - 96, DustY, 64, DustH, DustPieces + i * DustRoom, 0);
  pressB(118);
  noClip();
}
static __attribute__((noinline)) void startScreen() {
  playTheme(ThemeMenu);
  menuBegin();
  crowded = true;
  int8_t lean = 0, leanY = 0;   // -64 to 64
  uint16_t drift = 0, held = 0, shown = 999;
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
    int8_t chosen = 0;
    while (true) {
      int8_t line = 0;   // 0 is STORY
      if (!back) {
        menuBegin();
        list.pinupX = -PinupW;
        playTheme(ThemeMenu);
        chosen = menu(HeadMenu, saved ? TX(LOCA_continue) : TX(LOCA_mainMenu), 5 + saved, chosen);
        if (chosen < 0) break;
        line = chosen - saved;
        if (line < 0) return Continue;
        randomState += pictureCount;
      }
      if (line == 3) { storyWon ^= SoundOff; if (!saved) match.day = 0; saveMatch(); }
      if (line == 4) { playTheme(ThemeScene4); playScene(TX(storyCredits)); }   // the story's credits roll, A or B leaves
      if (line > 2) continue;
      if (saved && showBox(TX(LOCA_giveUpBattle), noYes, 3) != 1) continue;   // a new match takes the save's place
      if (!line) {
        uint8_t m = storyScreens(back);
        back = false;
        if (m != Continue) return m;
        continue;
      }
      struct { uint8_t at, count; AWText names; } maps;   // each list shows its own lines
      FX::seekData(mapLists + line * 4 - 4);
      fxReadBytes((uint8_t *)&maps, sizeof(maps));
      list.at = maps.at;
      int8_t map = menu(HeadMaps, maps.names, maps.count, 0);
      if (map >= 0) return fxPeek(mapLines + maps.at + map) | (line == 1 ? VsAI : 0);
    }
  }
}

// The end of a match: the menu screen with VICTORY, DEFEAT or DRAW on top and the result on a plate, B goes on.
static void results() {
  bool hotSeat = match.aiSide == NoAI, won = winner == viewer + 1;
  menuBegin();
  list.pinupX = -PinupW;
  menu(winner == 3 ? HeadDraw : hotSeat || won ? HeadVictory : HeadDefeat,
       winner == 3 ? TX(LOCA_draw) : !hotSeat ? (won ? TX(LOCA_youWin) : TX(LOCA_youLose)) : winner == 1 ? TX(LOCA_p1Wins) : TX(LOCA_p2Wins), 1, 0);
}
