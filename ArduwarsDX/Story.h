#pragma once
// Story mode, carried over from Arduwars FX (see Story.h there): the continent with its missions, the scenes, the end credits.
// New for this device: everything comes from the card. The continent lies there like a match map (slabs) and is made fresh for every picture,
// flags and portraits are pieces, the end credits one tall picture. No map is loaded meanwhile: the whole pool is cache.
// The speakers stand on their box, head to hips. The end credits have their own 16 colors, those of the end picture.
constexpr uint8_t FogMission = 11, SnapDistance = 32;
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
static int medalOf(uint8_t m) { return (kept.medals[0] >> m & 1) + (kept.medals[1] >> m & 1); }   // of a won mission: 0 Easy, 1 Normal, 2 Hard
static bool isOpen(uint8_t m) { return story.open >> m & 1; }
static __attribute__((noinline)) bool isShown(uint8_t m) { return (storyWon | story.open) >> m & 1; }   // won or open: its mark is on the continent
static __attribute__((noinline)) int boxByte() { return cardPeek(TextBase + story.box - 1); }   // in front of a box: who speaks
static int spotX(uint8_t m) { return missionByte(m, MisX) * 3 - camX; }   // the card has the spots of the 512x256 continent, this one is 1.5 times as big
static __attribute__((noinline)) int spotY(uint8_t m) { return missionByte(m, MisY) * 3 / 2 - camY; }

// The marks' beat: each mission is 9 pictures ahead of the one before, so few flags change in the same picture.
constexpr uint8_t FlagStep = 48 / FlagFrames;   // pictures per frame, a whole wave takes 48
static uint8_t markBeat(uint8_t m) { return story.wave + m * 9; }   // 230 at most, 16 missions
static void drawMark(uint8_t m) {
  int x = spotX(m), y = spotY(m);
  if (m == story.shown) drawCells(x - 24, y - 12, 48, 24, CursorPieces, 0);
  if (isWon(m)) {
    drawCells(x - 7, y - 25, 32, 32, FlagPieces + markBeat(m) / FlagStep % FlagFrames * FlagRoom, 0);
    drawCells(x + 2, y - 8, 17, 17, FlagMedalPieces + medalOf(m) * FlagMedalRoom, 0);
  }
  else {
    if (markBeat(m) & 16) { fillRect(x - 5, y - 5, 10, 10, Black); fillRect(x - 4, y - 4, 8, 8, White); }
    fillRect(x - 2, y - 2, 4, 4, Black);
  }
}
// The letters of the box, number `from` up to `to`. Sets story.full when the last one is among them.
DOOR(story, void, storyLetters, (uint8_t top, uint8_t from, uint8_t to), (top, from, to))
static void storyLettersIn(uint8_t top, uint8_t from, uint8_t to) {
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
// The clouds over the last missions drift 0 to 3 pixels to the right and back, in three beats. They are painted into copies of the continent (tools/dxcard.py).
uint8_t cloudTime;
static int cloudCopy() { const int t = cloudTime & 31; return (cloudTime >> 5) * 3 + (t >= 11) + (t >= 22); }
constexpr uint8_t CardTop = 48, SceneTop = 81, FaceTop = SceneTop - 80, BarTop = 85, BadgeTop = 56;
static void storyPrompt() { hint(PromptStamp, isWon(story.shown) ? PromptReplay : PromptStart); }
// The continent and its marks down to row `end` of the screen.
static __attribute__((noinline)) void drawContinent(int end) {
  const int slab = camX / 48;
  view.shift = camX - slab * 48;
  view.dim = view.bar = false;
  openRows(ContinentLists + slab * 25 + (isWon(FogMission) ? 0 : cloudCopy() + 1), camY);
  thingCount = 0;
  memset(fogAround, 0, sizeof fogAround);
  memset(rangeOf, 0, sizeof rangeOf);
  litGone();
  { InRoom<Room_map> in; while (!drawRows(camY, camY + end)) readBlock(0); }
  setClip(0, 0, WIDTH, end);
  for (uint8_t m = 0, n = MissionCount; m < n; m++) if (isShown(m)) drawMark(m);
  noClip();
}
// One picture. A scene stands still but for its letters, and so does what lies under a box.
static __attribute__((noinline)) void drawStory() {
  const int cx = story.camX * 2, cy = story.camY;
  const bool all = drawAll, card = story.speaker == 2;
  const uint8_t was = story.shown, top = card ? CardTop : SceneTop + 10;
  if (story.speaker > 3) story.shown = cx != camX || cy != camY ? 255 : story.chosen;   // the name box and the cursor only where it stands still
  shownX = camX = cx;
  shownY = camY = cy;
  drawAll = false;
  if (story.speaker < 3) {
    textWhite = true;
    if (all) {
      if (card) fillRect(0, 0, WIDTH, HEIGHT, Black); else drawContinent(SceneTop);
      for (uint8_t side = 0; side < 2; side++)
        if (story.faces[side] != 255) drawCells(side * 72, FaceTop, 56, 80, FacePieces + story.faces[side] * FaceRoom, side * DrawMirror | (side == story.speaker ? 0 : DrawDone));
      if (!card) {   // black below, the name on a tag on the speaker's side
        fillRect(0, SceneTop, WIDTH, HEIGHT - SceneTop, Black);
        const int tag = boxByte();   // who speaks, and on which side (tools/story.py)
        stamp(TagStamp + tag * 2, tag & 1 ? 32 : 0, SceneTop - 5, 13);
      }
      story.drawn = 0;
    }
    storyLetters(top, story.drawn, story.typed);
    textWhite = false;
    story.drawn = story.typed;
    if (story.full && !all) {   // the arrow blinks
      printGray = pictureCount & 16 ? White : Black;
      printCharAt(115, 121, '&');
      printGray = Black;
    }
    return;
  }
  if (story.box && !all) return;
  cloudTime++;
  const bool named = story.shown < 16;
  const bool fresh = all || story.shown != was;
  drawContinent(named && !fresh ? BarTop : HEIGHT);
  if (!named) return;
  if (fresh) film(BarFilm + story.shown * 5, BarTop, 36);   // the finished bar (tools/prompts.py) is as wide as the screen
  if (story.box) return;
  storyPrompt();   // its lines move
  if (isWon(story.shown)) drawCells(88, BadgeTop - (0x44 >> story.shown & 1) * 7, 40, 40, BadgePieces + medalOf(story.shown) * BadgeRoom, 0);   // Ember Works and Listening Post are long names: higher there
}

static void storyBegin() {   // no map from here on: all of the pool is cache
  enter(AWScene::Story);
  sceneColors();   // back from the continent of storyMap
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
// The end credits: a finished picture on the card for each row they roll (rollFilm in tools/dxcard.py): in front the names, the panels are windows to drawings that
// roll slower, under them the end picture, which moves all the time. A row every 3 pictures, with A held 4 rows every picture. B leaves.
// Then the end picture moves on in a loop: rows 54 to 101 from EndLoop, a step every 6 pictures, 8 rows (a block) a picture.
ROOM(story, roll) static void roll() {
  enter(AWScene::Roll);
  const int end = RollLast * 3;
#ifdef CHSIM
  bool looped = false;
#endif
  for (int t = 0, at = -1;;) {
    sent();
    const int row = min(t, end) / 3;
    auto loop = [&](int n) { rowsAt(StripBlock + EndLoop + n, 54 + n % 6 * 8, 8, 0, 64); };
    if (row != at) screenRows(RollFilm + (at = row) * 16, 0, WIDTH);
    else if (t >= end) loop(t - end);
#ifdef CHSIM
    checkScreen(HEIGHT, [&] { screenRows(RollFilm + at * 16, 0, WIDTH); if (t >= end) for (int i = 5; i >= 0; i--) loop((t - end - i + (looped ? EndSteps * 6 : max(0, i - t + end))) % (EndSteps * 6)); });
#endif
    nextPicture();
    if (t < end) t = min(t + (buttonsNow & A_BUTTON ? 12 : 1), end);
    else if (++t == end + EndSteps * 6) {
      t = end;
#ifdef CHSIM
      looped = true;
#endif
    }
    if (confirmed()) return;
  }
}
DOOR(story, void, playScene, (AWText at), (at))
static void playSceneIn(AWText at) {
  storyBegin();
  story.wave = 0;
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
  gfx_pal[4] = 0xBBA6;    // the medals' bronze and gold: only the portraits use these two, and none shows here (tools/medals.py)
  gfx_pal[14] = 0xFE68;
  gfx_setPalette(gfx_pal, 16);
  InRoom<Room_map> in;   // for all the pictures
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
static bool ormNew;   // the last mission is won for the first time
static void menuBegin(AWScene s);
static void unlocked(int who);
// STORY in the start box, or back from a mission. Returns StoryMission + the mission to play, or 255: back to the start box.
static int storyScreens(bool back) {
  if (back) {
    uint8_t m = match.mission - 1;
    storyCamera(m, true);
    if (winner != Quit) playScene(winner == 1 ? missionText(m, MisAfter) : TX(storyLost));
    if (ormNew) { ormNew = false; menuBegin(AWScene::Menu); unlocked(Orm); }   // after the end credits
  } else if (!storyWon) {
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
