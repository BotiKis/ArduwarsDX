#pragma once
// Story mode, carried over from Arduwars FX (see Story.h there): the continent with its missions, the scenes, the end credits.
// New for this device: the picture is changed in small steps, because everything comes from the card. The continent lies there
// like a map (V, H, S blocks), flags, portraits and fog as pieces, the end credits as one tall picture. No map is loaded meanwhile: the whole pool is cache.
// The speakers stand on their box, head to hips. The end credits have their own 16 colors, those of the end picture.
constexpr uint8_t FogMission = 10, SnapDistance = 32;
constexpr uint8_t DPad = UP_BUTTON | DOWN_BUTTON | LEFT_BUTTON | RIGHT_BUTTON;

// A picture of up to 16 pieces from piece `first` on: how many follow stands in the piece (tools/dxcard.py).
static __attribute__((noinline)) void drawCells(int x, int y, int w, int h, int first, int how) {
  if (!inClip(x, y, x + w, y + h)) return;
  for (uint8_t more = 1; more; first++) {
    const uint8_t *p = cached(first);
    more = p[4] & 15;
    int top = y + int8_t(p[3]);
    if (top < clipY1 && top + p[1] > clipY0) drawPiece(first, how & DrawMirror ? x + w - 24 : x, y, how);   // a piece is mirrored in a box 24 wide
  }
}
static bool isWon(uint8_t m) { return storyWon >> m & 1; }
static bool isOpen(uint8_t m) { return story.open >> m & 1; }
static __attribute__((noinline)) bool isShown(uint8_t m) { return (storyWon | story.open) >> m & 1; }   // won or open: its mark is on the continent
static __attribute__((noinline)) int boxByte() { return cardPeek(TextBase + story.box - 1); }   // in front of a box: who speaks
static int spotX(uint8_t m) { return missionByte(m, MisX) * 3 - camX; }   // the card has the spots of the 512x256 continent, this one is 1.5 times as big
static __attribute__((noinline)) int spotY(uint8_t m) { return missionByte(m, MisY) * 3 / 2 - camY; }

// The marks' beat: each mission is 9 pictures ahead of the one before, so few flags change in the same picture.
constexpr uint8_t FlagStep = 48 / FlagFrames;   // pictures per frame, a whole wave takes 48
static uint8_t markBeat(uint8_t m) { return story.wave + m * 9; }   // 221 at most
static void drawMark(uint8_t m) {
  int x = spotX(m), y = spotY(m);
  if (m == story.shown) drawPicture(PicCursor, x - 24, y - 12);
  if (isWon(m)) drawCells(x - 7, y - 25, 32, 32, FlagPieces + markBeat(m) / FlagStep % FlagFrames * FlagRoom, 0);
  else {
    if (markBeat(m) & 16) { fillRect(x - 5, y - 5, 10, 10, Black); fillRect(x - 4, y - 4, 8, 8, White); }
    fillRect(x - 2, y - 2, 4, 4, Black);
  }
}
// The letters of the box, number `from` up to `to`. Sets story.full when the last one is among them.
static void storyLetters(uint8_t top, uint8_t from, uint8_t to) {
  int y = top + 2;
  const uint8_t left = 4;
  printX = left;
  seekText(story.box);
  int n = 0;
  for (char c; ; n++) {
    c = cardByte();
    if (!c) { story.full = true; return; }
    if (n >= to) return;
    if (c == '\n') { printX = left; y += LetterH; }
    else if (n >= from) { printY = y; printChar(c); }
    else printX += *letter(c);
  }
}
// The fog over the last missions: 6 clouds drift 0 to 3 pixels to the right and back, each its own beat. The time stands still while the camera moves.
const int16_t fogSpots[] = { 520, 82, 568, 84, 612, 84, 487, 42, 535, 42, 583, 42 };   // x, y
#define fogSpots tables.fogSpots
uint8_t fogTime;
static int fogDrift(uint8_t i) { uint8_t t = uint8_t(fogTime + i * 85) >> 5; return t & 4 ? 7 - t : t; }
constexpr uint8_t CardTop = 48, SceneTop = 81, FaceTop = SceneTop - 80, BarTop = 85, BadgeTop = 63;
static void storyPrompt() { hint(PromptStamp, isWon(story.shown) ? PromptReplay : PromptStart); }
// A part of the screen from scratch.
static __attribute__((noinline)) void storyRedraw(int x0, int y0, int x1, int y1) {
  setClip(x0, y0, x1, y1);
  if (clipX0 >= clipX1 || clipY0 >= clipY1) return noClip();   // the prompt is drawn after it
  bool card = story.speaker == 2;
  if (card) {
    fillRect(0, 0, WIDTH, HEIGHT, Black);
    textWhite = true;
  } else {
    fillMap(clipX0, clipY0, clipX1, clipY1);
    if (!isWon(FogMission)) {
      for (uint8_t i = 0; i < 6; i++) drawCells(fogSpots[i * 2] + fogDrift(i) - camX, fogSpots[i * 2 + 1] - camY, 72, 72, FogPieces + i % 3 * FogRoom, 0);
    }
    for (uint8_t m = 0, n = MissionCount; m < n; m++) {
      if (!isShown(m)) continue;
      int x = spotX(m), y = spotY(m);
      if (inClip(x - 24, y - 25, x + 25, y + 12)) drawMark(m);
    }
  }
  if (story.speaker < 3) {
    for (uint8_t side = 0; side < 2; side++)
      if (story.faces[side] != 255) drawCells(side * 72, FaceTop, 56, 80, FacePieces + story.faces[side] * FaceRoom, side * DrawMirror | (side == story.speaker ? 0 : DrawDone));
    if (!card) {   // black below, the name on a tag on the speaker's side
      fillRect(0, SceneTop, WIDTH, HEIGHT - SceneTop, Black);
      const int tag = boxByte();   // who speaks, and on which side (tools/story.py)
      stamp(TagStamp + tag * 2, tag & 1 ? 32 : 0, SceneTop - 5, 13);
      textWhite = true;
    }
    storyLetters(card ? CardTop : SceneTop + 10, 0, story.typed);
  } else if (story.shown < 16 && clipY1 > BadgeTop) {
    noClip();   // the finished bar (tools/prompts.py) is as wide as the screen
    film(BarFilm + story.shown * 5, BarTop, 36);
    if (!story.box) {   // no list over it
      storyPrompt();
      if (isWon(story.shown)) drawCells(100, BadgeTop, 32, 32, BadgePieces, 0);
    }
  }
  textWhite = false;
  noClip();
}
static __attribute__((noinline)) void redrawMark(uint8_t m) { int x = spotX(m), y = spotY(m); storyRedraw(x - 24, y - 25, x + 25, y + 12); }

// The marks that change in this picture: of a flag only the cloth, of an open mission the blinking ring.
static void stepMarks() {
  for (uint8_t m = 0, n = MissionCount; m < n; m++) {
    if (!isShown(m) || markBeat(m) % (isWon(m) ? FlagStep : 16)) continue;
    int x = spotX(m), y = spotY(m);
    if (isWon(m)) storyRedraw(x - 2, y - 20, x + 21, y - 6); else storyRedraw(x - 5, y - 5, x + 5, y + 5);
  }
}

// One picture: what changed since the last one.
static __attribute__((noinline)) void drawStory() {
  int cx = story.camX * 2, cy = story.camY, dx = camX - cx, dy = camY - cy;
  if (dx > 32 || dx < -32 || dy > 32 || dy < -32) drawAll = true;
  uint8_t was = story.shown;
  if (story.speaker > 3) story.shown = dx || dy ? 255 : story.chosen;
  shownX = camX = cx;
  shownY = camY = cy;
  if (drawAll) {
    drawAll = false;
    storyRedraw(0, 0, WIDTH, HEIGHT);
    story.drawn = story.typed;
    return;
  }
  if (story.speaker < 3) {   // a scene: the next letters
    bool card = story.speaker == 2;
    textWhite = true;
    storyLetters(card ? CardTop : SceneTop + 10, story.drawn, story.typed);
    textWhite = false;
    story.drawn = story.typed;
    if (story.full) {   // the arrow blinks
      printGray = pictureCount & 16 ? White : Black;
      printCharAt(115, 121, '&');
      printGray = Black;
    }
    return;
  }
  if (story.shown != was) {   // the name box and the cursor come or go, where they stand in the old picture
    camX += dx; camY += dy;
    storyRedraw(0, BadgeTop, WIDTH, HEIGHT);
    if (was < 16) redrawMark(was);
    if (story.shown < 16) redrawMark(story.shown);
    camX = cx; camY = cy;
  }
  if (dx || dy) {
    gfx_scroll(0, HEIGHT, dx, dy);
    if (dy) storyRedraw(0, dy > 0 ? 0 : HEIGHT + dy, WIDTH, dy > 0 ? dy : HEIGHT);
    if (dx) storyRedraw(dx > 0 ? 0 : WIDTH + dx, 0, dx > 0 ? dx : WIDTH, HEIGHT);
  } else if (!story.box) {
    fogTime++;
    if (!isWon(FogMission))
      for (int i = 0; i < 6; i++)   // a cloud that takes its next step
        if (!(uint8_t(fogTime + i * 85) & 31)) { int16_t x = fogSpots[i * 2] - camX, y = fogSpots[i * 2 + 1] - camY; storyRedraw(x, y, x + 75, y + 72); }
  }
  if (story.box) return;   // a box lies over it
  stepMarks();
  if (story.shown < 16) storyPrompt();   // its lines move
#ifdef CHSIM
  checkScreen(HEIGHT, [] { storyRedraw(0, 0, WIDTH, HEIGHT); });
#endif
}

static void storyBegin() {   // no map from here on: all of the pool is cache
  enter(AWScene::Story);
  mapHdr = { 0, 0, 0, ContinentWide, { StripBlock + ContinentStrip + continentPart[0], StripBlock + ContinentStrip + continentPart[1], StripBlock + ContinentStrip + continentPart[2] } };
  clearCache(0);
  drawAll = true;
}
// The camera goes to mission m's place (MisCam: x, then y, as story.camX and camY), at once or a quarter of the way.
static void storyCamera(uint8_t m, bool now) {
  int to = missionByte(m, MisCam);
  for (int i = 0; i < 2; i++) {
    int16_t &cam = (&story.camX)[i];
    to |= cardByte() << 8;
    cam = now ? to : cam + ((to - cam) >> 2);
    to = cardByte();
  }
}
// The end credits: one tall finished picture on the card (rollStrip in tools/dxcard.py), panels and names, under them the end picture, the menu's
// (wave) with black rows instead. It rolls a row every 3 pictures, with A held 2 rows every picture. B leaves, the menu's also ends by itself.
// The end picture moves on in a loop: rows 54 to 101 from EndLoop, a step every 6 pictures, 8 rows (a block) a picture.
// The screen is black when it starts, as the picture's first 124 rows: only the 9 rows from 119 on are drawn then.
static void roll() {
  enter(AWScene::Roll);
  const int end = (RollRows - HEIGHT) * 3;
#ifdef CHSIM
  bool looped = false;
#endif
  for (int t = 0, at = -LetterH;;) {
    sent();
    const int rows = min(t, end) / 3 - at;
    auto loop = [&](int n) { rowsAt(StripBlock + EndLoop + n, 54 + n % 6 * 8, 8, 0, 64); };
    if (rows) {
      gfx_scroll(0, HEIGHT, 0, -rows);
      setClip(0, HEIGHT - rows, WIDTH, HEIGHT);
      rowsAt(StripBlock + RollStrip + story.wave * RollBlocks, -(at += rows), RollRows, 0, 64);
      noClip();
    } else if (t >= end) loop(t - end);
#ifdef CHSIM
    checkScreen(HEIGHT, [&] { rowsAt(StripBlock + RollStrip + story.wave * RollBlocks, -at, RollRows, 0, 64); if (!story.wave && t >= end) for (int i = 5; i >= 0; i--) loop((t - end - i + (looped ? EndSteps * 6 : max(0, i - t + end))) % (EndSteps * 6)); });
#endif
    nextPicture();
    if (story.wave && t >= end) return;
    if (t < end) t = min(t + (buttonsNow & A_BUTTON ? 6 : 1), end);
    else if (++t == end + EndSteps * 6) {
      t = end;
#ifdef CHSIM
      looped = true;
#endif
    }
    if (confirmed()) return;
  }
}
static void playScene(AWText at) {
  storyBegin();
  story.wave = at == TX(storyCredits);   // the credits from the menu: no end picture, they close by themselves
  story.faces[0] = story.faces[1] = 255;
  story.open = 0;
  story.chosen = story.shown = 255;
  while (true) {
    seekText(at);
    uint8_t step = cardByte(), arg = cardByte();
    if (!step) break;
    if (step & 0x40) { storyCamera(arg, true); at += 2; continue; }
    uint8_t side = step & 3;
    if (step & 0x10) { story.faces[side] = arg; at += 2; continue; }
    if (side == 3) { roll(); break; }
    story.speaker = side;
    story.box = at + 2;
    story.typed = 0;
    story.full = false;
    drawAll = true;
    while (true) {
      drawScene();
      nextPicture();
      if (story.typed < 250) story.typed += 2;
      if (backed()) goto skip;
      if (confirmed()) {
        if (story.full) break;
        story.typed = 250;
      }
    }
    at = story.box + textLength(story.box) + 1;
  }
skip:
  story.speaker = 255;
}
// The continent until START on an open or won mission (returns it) or QUIT (-1).
static int storyMap() {
  storyBegin();
  story.speaker = 255;
  const int count = MissionCount;
  story.open = story.wave = story.box = 0;
  story.chosen = 255;
  for (uint8_t m = 0; m < count; m++) {
    int needs = missionByte(m, MisNeeds) | missionByte(m, MisNeedsHigh) << 8;
    if (isWon(m) || (needs & storyWon) != needs) continue;
    story.open |= 1 << m;
    if (story.chosen > 15) story.chosen = m;
  }
  if (story.chosen > 15) story.chosen = 0;
  storyCamera(story.chosen, true);
  playTheme(cardPeek(missionThemes + 1 + story.chosen));   // the chapter of the first open mission
  while (true) {
    drawScene();
    nextPicture();
    if (++story.wave >= 96) story.wave = 0;   // two waves of the flags, three blinks of the rings
    uint8_t b = buttonsNow;
    for (int i = !(b & A_BUTTON); i < 2; i++) {
      if (b & LEFT_BUTTON && story.camX) story.camX--;
      if (b & RIGHT_BUTTON && story.camX < 320) story.camX++;
      if (b & UP_BUTTON && story.camY > 1) story.camY -= 2;
      if (b & DOWN_BUTTON && story.camY < 255) story.camY += 2;
    }
    uint16_t best = SnapDistance;   // let go: the open or won one nearest the middle
    story.chosen = 255;
    if (!(b & DPad))
      for (uint8_t m = 0; m < count; m++) {
        if (!isShown(m)) continue;
        int x = missionByte(m, MisX) * 3 - story.camX * 2 - 64, y = missionByte(m, MisY) * 3 / 2 - story.camY - 60;
        uint16_t d = (x < 0 ? -x : x) + (y < 0 ? -y : y);
        if (d < best) { best = d; story.chosen = m; }
      }
    if (story.chosen < 16) storyCamera(story.chosen, false);
    if (confirmed()) {
      static const AWText options[] = { TX(LOCA_start), TX(LOCA_quitToMenu), TX(LOCA_back) };
      bool noOne = story.chosen > 15;
      story.box = 1;
      drawAll = true;
      int c = showBox(0, options, noOne ? 6 : 7);
      drawAll = true;
      if (c == 1) c = isYes(TX(LOCA_quitMenuAsk)) ? 3 : -1;
      story.box = 0;
      drawAll = true;
      if (c == 0) return story.chosen;
      if (c == 3) return -1;
    }
  }
}
// STORY in the start box, or back from a mission. Returns StoryMission + the mission to play, or 255: back to the start box.
static int storyScreens(bool back) {
  if (back) {
    uint8_t m = match.mission - 1;
    storyCamera(m, true);
    if (winner != Quit) playScene(winner == 1 ? missionText(m, MisAfter) : TX(storyLost));
  } else if (!(storyWon & ~WicketFound)) {
    storyCamera(0, true);
    playTheme(ThemeScene1);
    playScene(TX(storyScenes));
    storyCamera(0, true);
    playScene(missionText(0, MisBefore));
  }
  int m = storyMap();
  if (m < 0) return 255;
  if (m) playScene(missionText(m, MisBefore));
  return StoryMission + m;
}
