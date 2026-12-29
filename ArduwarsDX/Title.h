#pragma once
// The start screen, the menu screen and the results, after Title.h of the FX game, on 128 rows. Stand-in pictures and layout.
// B confirms, A goes back.

// The menu, the map picker and the results: finished screens on the card (spikes/menu/bake.py), 8 rows a block. Only the results draw a box on theirs.

// The end of a match: VICTORY on a white strip across, under it the share of units and buildings, the bars in the armies' colors.
ROOM(menu, resultBox) static void resultBox(int, int rows) {   // the words and the strip are in the picture: here come the numbers and the bars. Only with a whole new picture
  if (rows != HEIGHT) return;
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
static __attribute__((noinline)) void menuRows(int y0, int y1) {   // the rows of the finished screen behind a list or a dial
  gfx_wait();
  setClip(0, y0, WIDTH, y1);
  screenRows(list.screen, 0, WIDTH);
  noClip();
  none(over);
}
static void drawMenu() { AWRect o = over; menuRows(o.y0, some(o) ? o.y1 : o.y0); }   // behind a list: what it covered

// No map from here on: the whole pool is cache.
static void menuBegin(AWScene s) {
  enter(s);
  clearCache(0);
}
// A finished screen, all of it, only when it is another one.
static __attribute__((noinline)) void showScreen(uint32_t n) {
  if (list.screen != n) { list.screen = n; menuRows(0, HEIGHT); }
#ifdef CHSIM
  checkScreen(HEIGHT, [] { menuRows(0, HEIGHT); });
#endif
  nextPicture();
}

// A screen of finished pictures is a net of places in the card's data part (tools/nets.py writes them with the rules of each screen).
// A place is a run of pictures, one after the other: the first one (blocks from BakeBlock on) and how many, where it goes on after the last one and
// with A, B, UP, DOWN, UP and DOWN at once (0: that button does nothing here, Beep: only its beep), the rows drawn, its colors, flags 1: B comes
// before A when both are pressed in one picture, 2: LEFT and RIGHT are UP and DOWN. A way from Leave on leaves the screen with that number. A picture that is on screen already is
// not read again. Behind a place can lie 8 bytes for each of its pictures, for what the screen draws over it (more: where they lie, and the rows
// of a new picture, 0 if it is the old one). `more` is called twice more, so a screen's own sounds start when they did with a loop of its own:
// with Pressed when the buttons are read, before their ways, and with Came for a picture that is about to be drawn.
constexpr uint16_t Leave = 0x8000, Beep = 1;
constexpr int8_t Came = -1, Pressed = -2;
struct AWPlace { uint32_t run; uint16_t next, to[5]; uint8_t rows, colors, flags; };
ROOM(menu, netAt) static const uint8_t *netAt(int a) { return cached(DataTag | (Nets + a) / WindowSize) + a % WindowSize; }
static int shown;   // the picture on screen, from BakeBlock on
ROOM(menu, walk) static uint8_t walk(int at, void (*more)(int, int)) {
  AWPlace place;
  int t = 0, read = -1, colors = -1;
  shown = -1;
  while (true) {
    if (at != read) memcpy(&place, netAt((read = at) * 4), sizeof place);
    const int own = at * 4 + sizeof place + t * 8;
    more(own, Came);
    gfx_wait();
    if (place.colors != colors) {
      memcpy(gfx_pal, netAt((colors = place.colors) * 32), 32);
      gfx_setPalette(gfx_pal, 16);
    }
    const int picture = (int(place.run << 8) >> 8) + t * 16, rows = picture != shown ? place.rows : 0;   // the results' pictures lie in front of BakeBlock
    film(shown = picture, 0, rows);
    more(own, rows);
#ifdef CHSIM
    if (scene == AWScene::Menu && place.next == at) checkScreen(HEIGHT, [&] { film(picture, 0, HEIGHT); more(0, HEIGHT); });
#endif
    none(over);
    nextPicture();
    more(own, Pressed);
    if (++t == int(place.run >> 24)) { t = 0; at = place.next; }
    int b = buttonsNow & ~buttonsBefore;
    if (place.flags & 2) b |= b >> 2 & (UP_BUTTON | DOWN_BUTTON);
    b &= 15;   // A, B, UP, DOWN
    if ((b & 12) == 12) b ^= 12 ^ 16;   // UP and DOWN at once: a way of its own
    for (int i = 0; i < 5; i++) {
      const int k = i < 2 ? i ^ (place.flags & 1) : i, to = place.to[k];
      if (!(b >> k & 1) || !to) continue;
      if (to != Beep) { at = to; t = 0; }
      playSound(k < 2 ? k ^ 1 : SoundCursor);   // A back, B confirm
      break;
    }
    if (at >= Leave) return at;   // its low byte is the number
  }
}

// The main menu: CONTINUE (only with a saved battle), STORY, VS AI, VS PLAYER, HANDBOOK, OPTIONS as slices of their pictures, one under the other.
// The chosen one is open and in color, the others are gray. Another entry: its slice opens while the old one closes. The names answer at once.
// Films: for every entry 64 pictures round and round, 2 it goes with (DOWN), 2 (UP), 7 it comes with (DOWN), 7 (UP). The names are in them.
// HANDBOOK, the rules as a list of topics with a page each, is only pictures and net (tools/nets.py, spikes/handbook of the workspace), it never leaves tileMenu.
enum : uint8_t { TileContinue, TileStory, TileAI, TilePlayer, TileOptions };
// All missions are won: the lowest of their medals stands beside STORY. MedalRows (tools/medals.py): for every film its row at rest, then in the 18 pictures of the ways.
ROOM(menu, tileMedal) static void tileMedal(int, int rows) {
  constexpr int All = (1 << MissionCount) - 1;
  const unsigned n = (shown - int(MenuFilm)) / 16;
  if (rows <= 0 || storyWon != All || n >= 12 * 82) return;
  const int film = n / 82, at = n % 82;
  drawPiece(MedalPieces + film % 6 * 3 + (kept.medals[0] == All) + (kept.medals[1] == All), 111, int8_t(cardPeek(MedalRows + film * 19 + max(at - 63, 0))), 0);
}
DOOR(menu, uint8_t, tileMenu, (int chosen, bool saved), (chosen, saved))
static uint8_t tileMenuIn(int chosen, bool saved) {   // the chosen entry on B, 255 on A
  menuBegin(AWScene::Tiles);
  return walk(chosen * MenuEach + saved * MenuSaved, tileMedal);
}

// The options, a screen of its own that pushes the main menu out to the left: one list on a tilted panel, a section's header stays at the top until the next
// one pushes it out. All pictures come finished (spikes/mainmenu/bakeoptions.py, the list of the options is there): every option at rest, NO and YES of
// DELETE SAVE?, the panel comes in, it goes, the way to every option (DOWN, then UP), the slide. tools/nets.py makes the net of them.
// CREDITS is a type plate whose text burns in: pictures and net only (spikes/credits-menu/bakecredits.py).
// Their own part: the difficulty's word and the levels' steps over the picture. A picture's 8 bytes: where these five stand (-128: not there), how far the
// panel still is to the right, the first row below the header, and the option that is lit, whose value LEFT and RIGHT change (+ 16: not now),
// OptionAsking in the question, or OptionDelete for the picture after YES: the battle and the story go, the options stay.
// The Konami code: UP UP DOWN DOWN LEFT RIGHT LEFT RIGHT B A. The last A also leaves the options, then Wicket shows up.
static uint8_t codeStep;
static void konami(int b) {
  static const uint8_t code[] = { UP_BUTTON, UP_BUTTON, DOWN_BUTTON, DOWN_BUTTON, LEFT_BUTTON, RIGHT_BUTTON, LEFT_BUTTON, RIGHT_BUTTON, B_BUTTON, A_BUTTON };
  if (b && codeStep < sizeof code) codeStep = b == code[codeStep] ? codeStep + 1 : b != UP_BUTTON ? 0 : codeStep == 2 ? 2 : 1;   // a third UP: the last two count
}
ROOM(menu, optionLevels) static void optionLevels(int a, int rows) {
  const int8_t *d = (const int8_t *)netAt(a);   // nothing below reads the card's data part: it stays
  const int row = d[7];
  if (rows == Came) {
    if (row == OptionDelete) {
      match.day = 0;
      storyWon = kept.medals[0] = kept.medals[1] = 0;   // Wicket stays
      saveMatch();
      playSound(SoundDestroyed);
    }
    return;
  }
  if (rows == Pressed) {
    const int b = buttonsNow & ~buttonsBefore;
    konami(b);
    if (row == OptionAsking && b & (UP_BUTTON | DOWN_BUTTON) && b & (A_BUTTON | B_BUTTON)) playSound(SoundCursor);   // in the question the cursor's beep starts first, also when B or A ends it at once
    const int less = !!(b & LEFT_BUTTON) - !!(b & RIGHT_BUTTON);
    if (row < 5 && less && !(b & A_BUTTON)) {   // A leaves and changes nothing
      if (!row) { aiLevel = (aiLevel + 3 - less) % 3; playSound(SoundConfirm); return; }   // round and round
      uint8_t &q = quiet[row - 1];
      if (unsigned(q + less) <= Levels) { q += less; playSound(row == 3 ? SoundHit : SoundConfirm); }
    }
    return;
  }
  const int lit = row & 15;
  setClip(0, d[6], WIDTH, HEIGHT);
  if (d[0] != -128) stamp(OptionWord + (aiLevel * 2 + !lit) * 2, 32 + d[5], d[0], 20);
  for (int i = 0; i < 4; i++) if (d[i + 1] != -128)
    for (int b = 0; b < Levels; b++) {
      const int look = (i + 1 == lit) * 2 + (b < Levels - quiet[i]), x = 106 + d[5] + b * 4, y = d[i + 1] + 8 - b * 2;
      fillRect(x, y, 3, 2 + b * 2, "\x0C\x0E\x0B\0"[look]);
      fillRect(x, y, 3, 1, OptionSoft >> look * 4 & 15);   // a soft top
    }
  noClip();
}
// A character who can be picked from now on, Wicket or Orm: their half of the VS screen slides in, black around it, until B or A.
DOOR(menu, void, unlocked, (int who), (who))
static void unlockedIn(int who) {
  sent();
  fillRect(0, 0, WIDTH, HEIGHT, Black);
  newColors(ColorsVs + who * (Leads + 1) + Mira);
  playSound(SoundSkill);
  int t = 0;
  do {
    sent();
    film(VsFilm + ((who - 1) * 2 * 84 + t) * 8, 32, 64);
    if (++t == 84) t = 20;
    nextPicture();
  } while (!closed());
}
DOOR(menu, bool, options, (bool saved), (saved))
static bool optionsIn(bool saved) {   // -> if a battle is still saved
  if (saved) loadMatch(); else match.day = 0;
  codeStep = 0;
  walk(OptionNet + saved * OptionSaved, optionLevels);
  if (codeStep == 10) { wicket = 1; unlocked(Wicket); }
  if (aiLevel < kept.easiest) kept.easiest = aiLevel;   // for the saved match
  saveMatch();
  return match.day;
}

// The two dials, 4 screens from one place to the next. Up and down turn them, held they go on. The lines behind the name move: 24 rows of their own.
// maps: all maps, left and right go to the next category, that slides in sideways, 5 finished screens (tools/pickslide.py). Else the characters. text: whose choice it is, taken: the other player's, passed over.
// The map or the character (1 to 8, 9 is Wicket once he is found: then the dial has its own pictures, and so it has while Orm is locked), 255 on A.
DOOR(start, uint8_t, dial, (bool maps, int text, int taken), (maps, text, taken))
static uint8_t dialIn(bool maps, int text, int taken) {
  menuBegin(AWScene::Picker);
  const int more = hasWicket(), dark = !maps && ormLocked(), all = 8 + more, count = (maps ? PickCount : all) * 4, top = maps ? 88 : 77;
  int at = taken == 1 ? 4 : 0, to = at, held = 0, near = -1, drawn = -1, slide = 0;   // the screen, the one to go to, pictures UP or DOWN is held
  if (maps) newColors(text ? ColorsPicker : ColorsPickerBlue);
  while (true) {
    sent();
    const int next = (at + 2) / 4 % all;
    if (!maps && next != near) { near = next; newColors(ColorsPick + (dark && next == Orm - 1 ? Sable - 1 : next)); }   // the dark one has Sable's gray
    if (slide) {
      list.screen = SlideStrip + --slide * 16;
      if (slide % 5 == 0) slide = 0;
      menuRows(0, HEIGHT);
      drawn = -1;
    }
    else {
      list.screen = (maps ? DialStrip : LeadStrip + (dark * 68 + more * 32) * 16) + at * 16;
      if (at != drawn) { menuRows(0, top); menuRows(top + 24, HEIGHT); }   // else only the lines move
      drawn = at;
      film((maps ? PickFilm + at * 192 : CharLines + (dark * 17 + more * 8 + next) * 192) + tick() * 3, top, 24);
    }
    if (!maps) stamp(CharSides + text * 2, 32, 2, 15);
    nextPicture();
    if (backed()) return 255;
    const uint32_t place = pickMaps + to / 4 * 3;
    if (!(dark && to / 4 + 1 == Orm) && confirmed()) return maps ? cardPeek(place) : to / 4 + 1;
    if (at != to) at = (at + ((to - at + count) % count < count / 2 ? 1 : count - 1)) % count;
    const int b = buttonsNow;
    held = b & (UP_BUTTON | DOWN_BUTTON) ? held + 1 : 0;
    if (held == 1 || held > 15) {
      if (held > 15) held -= 5;
      slide = 0;
      playSound(SoundCursor);
      do to = (to + (b & DOWN_BUTTON ? 4 : count - 4)) % count; while (to / 4 + 1 == taken);
    }
    if (!maps) continue;
    if (justPressed(LEFT_BUTTON | RIGHT_BUTTON)) {
      const int right = justPressed(RIGHT_BUTTON);
      playSound(SoundCursor);
      slide = (to / 4 * 2 + right) * 5 + 5;
      at = to = cardPeek(place + 1 + right) * 4;
    }
  }
}

// The start screen until B. The layers glide with the D-pad, each its own distance, and glide back. That is all worked out by
// tools/dxcard.py: a whole screen per place of the glide, 33 across and 11 up and down (3 MB on the card). A picture reads one of them,
// 16 blocks, and draws what moves on its own into it, from TitleData in the pool:
// - the dust in front, a pixel every 2 pictures. The grass hides it.
// - the clouds, a pixel every 16 pictures, only where the plain sky is.
// - specks of dust behind the soldiers and the tank, a pixel every 8 pictures: a bit on the card says for each if it shows.
// - a light that runs over the DX every 5 seconds.
// Only the rows where something moved are drawn again.
constexpr int8_t FullLean = 64;
ROOM(start, glide) static void glide(int8_t &lean, int8_t target) {
  int8_t d = (target - lean) >> 3;
  lean += d ? d : (target > lean) - (target < lean);
}
ROOM(start, specks) static void specks(uint16_t picture, uint8_t step) {
  AWPicture dust;
  const uint8_t *b = dust.block(StripBlock + SpeckStrip + picture * 6 + step / 27), *shows = b + SpeckCount * 2 + step % 27 * ((SpeckCount + 7) / 8);
  for (uint8_t i = 0; i < SpeckCount; i++, b += 2) {
    if (!(shows[i >> 3] >> (i & 7) & 1)) continue;
    int x = b[0] - step;
    if (x < 0) x += 160;
    gfx_fb[b[1] * GFX_FB_STRIDE + (x >> 1)] |= x & 1 ? 0xF0 : 0x0F;   // color 15, dark tan
  }
}
static inline uint8_t dotAt(int x, int y) { return gfx_fb[y * GFX_FB_STRIDE + (x >> 1)] >> (x & 1) * 4 & 15; }
static inline void lightDot(int x, int y, uint8_t c) { uint8_t &p = gfx_fb[y * GFX_FB_STRIDE + (x >> 1)]; p = x & 1 ? (p & 15) | c << 4 : (p & 0xF0) | c; }
constexpr uint8_t CloudTop = 16, CloudBottom = 56, ShineBottom = 32;   // rows 16-55 hold the clouds, nothing above them moves
constexpr uint8_t DXLeft = 100, DXRight = 116, DXTop = 18, DXBottom = 26, NoShine = 14;
// The B button at the bottom, raised. PRESS and the pressed button are in the picture
static inline void raisedButton() {
  const uint8_t *in = pool + NoteAt;
  for (int y = 108; y < 127; y++) {
    uint8_t *to = gfx_fb + y * GFX_FB_STRIDE + 37;
    for (int i = 0; i < 10; i++) {
      uint8_t v = *in++;
      if ((v & 15) != 2) to[i] = (to[i] & 0xF0) | (v & 15);
      if (v >> 4 != 2) to[i] = (to[i] & 15) | (v & 0xF0);
    }
  }
}
ROOM(start, titleRows) static __attribute__((optimize("O2"))) void titleRows(int y0, int y1, uint16_t picture, int drift, uint8_t shine) {
  gfx_wait();
  setClip(0, y0, WIDTH, y1);
  screenRows(TitleStrip + picture * 16, 0, WIDTH);
  int leanX = picture % 33 * 4 - 64, leanY = picture / 33 * 12 - 60;
  if (y0 <= DXTop && shine < NoShine)
    for (int y = DXTop; y <= DXBottom; y++)
      for (int i = 0; i < 4; i++) {
        int x = DXLeft + shine * 2 - 4 + i - (y - DXTop) / 2;
        if (x < DXLeft || x > DXRight) continue;
        uint8_t c = dotAt(x, y);
        if (c == 7 || c == 5 || c == 12) lightDot(x, y, 9);   // the DX: pink, dark pink, gold
      }
  if (y0 < CloudBottom) {
    const uint8_t *r = pool + CloudsAt;
    for (unsigned i = 0; i < CloudRuns; i++, r += 3) {
      int x = r[0] + (leanX * -8 >> 6) - ((drift + 9) >> 4), y = r[1] + (leanY * -2 >> 6);
      uint8_t *row = gfx_fb + y * GFX_FB_STRIDE, c = r[2] & 1 ? 0x99 : 0x88;
      int q = x & 255, end = q + (r[2] >> 1);
      if (q >= WIDTH) { q = 0; end -= 256; }   // the runs go around after 256 columns
      for (end = min(end, int(WIDTH)); q < end; q++) {
        uint8_t &p = row[q >> 1], half = q & 1 ? 0xF0 : 0x0F;
        if (!((p ^ 0x22) & half)) p ^= (0x22 ^ c) & half;   // only over plain sky, color 2
      }
    }
  }
  if (y0 < DustY && y1 > ShineBottom) specks(picture, (drift >> 3) % 160);
  if (y1 == HEIGHT) {
    const uint8_t *top = pool + GrassAt + (GrassWide - WIDTH) / 2 - (leanX * 24 >> 6), *four = pool;
    int down = (leanY * 7 >> 6) - 8, from = (drift >> 1) % 160;
    uint8_t end[WIDTH];   // the dust ends above the grass and above PRESS B
    for (int x = 0; x < WIDTH; x++) end[x] = min(top[x] + down, int(pool[NoteTops + x]));
    for (int y = DustY; y < DustY + DustH; y++)
      for (int x = -from; x < 160 - from; x += 4) {
        uint8_t v = *four++;
        if (!v) continue;
        for (int q = x < -31 ? x + 160 : x; v; v >>= 2, q++)   // most of them are empty
          if (v & 3 && unsigned(q) < WIDTH && y < end[q]) lightDot(q, y, "\0\x9\x1\xF"[v & 3]);   // white, tan, dark tan
      }
    if ((drift & 31) >= 10) raisedButton();
  }
  noClip();
}
DOOR(start, void, startScreen, (), ())
static void startScreenIn() {
  playTheme(ThemeMenu);
  menuBegin(AWScene::Title);
  crowded = true;
  int8_t lean = 0, leanY = 0;   // -64 to 64
  int drift = 0, shown = 999;
  uint8_t shine = NoShine;
  clearCache(TitleKeep * 512);
  for (unsigned i = 0; i < TitleKeep; i++) unpackBlock(StripBlock + TitleData + i, pool + i * 512);
  while (true) {
    uint16_t picture = ((lean + FullLean) >> 2) + (leanY + FullLean) / 12 * 33;
    if (picture == shown && drift & 1 && ++shine == 5 * PicturesPerSecond / 2) shine = 0;
    if (picture != shown) titleRows(shown == 999 ? 0 : CloudTop, HEIGHT, picture, drift, shine);   // the rows above never glide, and the light waits
    else if (!(drift & 1)) titleRows(drift & 7 ? DustY : SpeckTop & ~7, HEIGHT, picture, drift, shine);
    else {
      bool cloud = (drift & 15) == 7;
      if (cloud || shine <= NoShine) titleRows(CloudTop, cloud ? CloudBottom : ShineBottom, picture, drift, shine);
    }
    shown = picture;
#ifdef CHSIM
    checkScreen(116, [&] { titleRows(0, HEIGHT, picture, drift, shine); });
#endif
    nextPicture();
    uint8_t b = buttonsNow;
    glide(lean, b & RIGHT_BUTTON ? FullLean : b & LEFT_BUTTON ? -FullLean : 0);
    glide(leanY, b & DOWN_BUTTON ? FullLean : b & UP_BUTTON ? -FullLean : 0);
    if (++drift == 20480) drift = 0;   // all of them are back at their start
    if (confirmed()) break;
  }
  crowded = false;
}

// Who plays: both players pick, or the player and then the dice for the computer. Then NAME against NAME. false: A on the first dial.
DOOR(start, bool, chooseLeads, (bool ai), (ai))
static bool chooseLeadsIn(bool ai) {
  leads = {};
  do {
    const int who = dial(false, ai * 2, 0);
    if (who == 255) return false;
    leads.who[0] = who;
    const int all = 8 + hasWicket(), dark = ormLocked();
    int far = pictureCount % (all - 1 - dark) + 1;   // the dice: so many places on from the player's
    far += dark && far >= (Orm - who + all) % all;   // Orm's place is left out
    leads.who[1] = ai ? (who - 1 + far) % all + 1 : dial(false, 1, who);
  } while (leads.who[1] == 255);
  int t = 0;
  do {
    sent();
    if (!t) newColors(ColorsVs + pairOf());
    for (int s = 0; s < 2; s++) film(VsFilm + (((leads.who[s] - 1) * 2 + s) * 84 + t) * 8, s * 64, 64);
    if (t == 5 || t == 16) playSound(SoundHit);
    if (++t == 84) t = 20;
    nextPicture();
  } while (!(closed()));
  return true;
}

// The title screens. Returns the map picked, + VsAI against the computer, StoryMission + a mission, or Continue (the saved match).
// back: from a story mission, straight to the continent.
static uint8_t titleScreens(bool back) {
  while (true) {
    if (!back) {
      loadMatch();   // the sound levels count from the first note on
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
      if (chosen == TileOptions) saved = options(saved);
      if (chosen > TilePlayer) continue;
      if (saved) {   // asked over the slices without their names
        list.screen = EntryStrip + chosen * 16;
        menuRows(0, HEIGHT);
        if (!isYes(TX(LOCA_giveUpBattle))) continue;
      }   // a new match takes the save's place
      if (chosen == TileStory) {
        int m = storyScreens(back);
        back = false;
        if (m != Continue) return m;
        continue;
      }
      uint8_t map;
      do map = dial(true, chosen == TileAI, -1); while (map != 255 && !chooseLeads(chosen == TileAI));
      if (map != 255) return map | (chosen == TileAI ? VsAI : 0);
    }
  }
}

// The end of a match: Mira slides in under VICTORY, DEFEAT or DRAW, a box with the numbers. B or A goes on.
DOOR(menu, void, results, (), ())
static void resultsIn() {
  menuBegin(AWScene::Menu);
  walk(ResultNet + (winner != 3 && match.aiSide != NoAI && winner != viewer + 1) * ResultLost, resultBox);
}
