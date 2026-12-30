#pragma once
// A turn, hot seat for 2 players on one device. Buttons: B confirms, A goes back.
// - Free cursor: B on an own unit that can still act selects it, B anywhere else opens End Turn.
// - Selected: the range and the arrow show. B on a tile in range walks there (or stays), then the unit
//   menu: Wait ends the unit's turn, Cancel (or A in the menu) puts it back and drops the selection. On the map A held pans faster.
// - End Turn: "N LEFT" jumps to a unit that can still act, 0 LEFT does nothing. END TURN wipes the map out, shows the
//   next player on black, and wipes in that player's view.
// Boxes, the walk and the wipe run their own loops: draw a picture, send it, think.
// Carried over from Arduwars FX. Not here yet: the AI (its hooks stay), the story.

enum class AWTurn : uint8_t { Free, Selected };
AWTurn turn = AWTurn::Free;
// What boxes and the wipe draw behind them: the map, black or the battle scene (Battle.h).
static void drawBattle();
static void drawStory();
static void drawMenu();
static void battleRows(int y0, int y1, uint8_t halves);

// Sends the picture just drawn. It returns at the start of the next one, with the buttons read: then think.
static bool hinted;   // hints stand in the lowest rows
// The enemy's turn with A held goes fast (hurry). After 2.5 seconds B Skip shows (skipHint): B, and the rest of the turn has no pictures at all.
constexpr uint8_t SkipTime = PicturesPerSecond * 5 / 2;
static uint8_t held;
static bool skipping;
static __attribute__((noinline)) bool hurry() { return aiTurn && (skipping || buttonsNow & A_BUTTON); }
constexpr int LinesOwn = 1 << Mira | 1 << Pip | 1 << Branka | 1 << Vree | 1 << Orm | 1 << Wicket, LinesNext = 1 << Twins | 1 << Sable;   // the ultimates of the own turn, and those through the enemy's
static uint8_t patched;   // PATCH UP is over at once: so many pictures its lines still run
static void paintBar();
static void stamp(int n, int x, int y, int h);
static void shopHead() { stamp(HeadStamp + ((leads.who[match.side] == Sable ? 2 : match.side) * HeadCount + bar.head - 1) * 3, 0, 0, BarH); }
static void nextPicture() {
  musicWork();
  glints(true);
  const bool barOn = scene == AWScene::Map && !wiping;
  if (barOn && !barDrawn) { paintBar(); if (bar.head) shopHead(); }
  barDrawn = barOn;
  int whose = 0;   // no lines over a list or a band
  if (barOn && !spot) {
    const int side = match.side;
    if (patched) patched--;
    if (patched || (LinesOwn | LinesNext) >> skillOn(side) & 1) whose = side + 1;
    else if (LinesNext >> skillOn(side ^ 1) & 1) whose = 2 - side;
  }
  lineSide = whose;
  lineEnd = hinted ? HEIGHT - 16 : HEIGHT;
  hinted = false;
  if (whose) stepLines();
#ifdef CHSIM
  barIn(true);
#endif
  sendPicture();
  if (!++pictureCount) cloudsBack ^= 14;
  if (!hurry()) held = 0;
  else if (held < SkipTime) held++;
  else if (justPressed(B_BUTTON)) skipping = true;
}

// A picture of the map: between two steps of thinking, a walk or a glide.
// The enemy's turn with A held: 2 of 3 have no picture, the map goes 3 times as fast (as battlePictures).
static void skipHint();
static __attribute__((noinline)) void mapPicture() {
  static uint8_t skip;
  if (skipping) skip = 2;
  if (skip) {
    skip--;
    if (hurry()) { musicWork(); return; }
  }
  drawMap();
  skipHint();
  nextPicture();
  if (hurry()) skip = 2;
}

// ---- Text and boxes ----

// A text is a 16-bit number in the code: its place in the card's data part, TX(LOCA_name). 0 is no text.
typedef uint16_t AWText;
constexpr uint32_t TextBase = mapText - 1;
#define TX(a) AWText((a) - TextBase)
static __attribute__((noinline)) void seekText(AWText t) { cardSeek(TextBase + t); }

// A text from the SD card (Assets/loca.txt) at x, y.
static void printAt(uint8_t x, uint8_t y, AWText text) {
  printX = x;
  printY = y;
  seekText(text);
  char c;
  while ((c = cardByte()) != 0) printChar(c);
}

static uint8_t textLength(AWText text) {
  seekText(text);
  int n = 0;
  while (cardByte()) n++;
  return n;
}

// A text's width in pixels plus `more`.
static __attribute__((noinline)) uint8_t textWidth(AWText text, int more) {
  seekText(text);
  while (uint8_t c = cardByte()) more += *letter(c);
  return more;
}

// The digits of n into p, at least `digits` of them. Returns the place after the last one.
static char *copyNumber(char *p, int n) {
  if (n > 9) p = copyNumber(p, n / 10);
  *p++ = '0' + n % 10;
  return p;
}

static void printNumber(int x, int y, int n) {
  printX = x;
  printY = y;
  char digits[5];
  char *end = copyNumber(digits, n);
  for (char *p = digits; p < end; p++) printChar(*p);
}

static __attribute__((noinline)) int numberWidth(int n) { int w = 0; do w += *letter('0' + n % 10); while (n /= 10); return w; }
// A number that ends at `right`.
static __attribute__((noinline)) void printRight(int right, uint8_t y, int n) {
  printNumber(right - (n ? numberWidth(n) : 5), y, n);
}

// B (confirm) or A (back) was pressed in this picture, with its beep. The chosen line after up and down, round the list.
static __attribute__((noinline)) bool confirmed() {
  if (!justPressed(B_BUTTON)) return false;
  playSound(SoundConfirm);
  return true;
}
static __attribute__((noinline)) bool backed() {
  if (!justPressed(A_BUTTON)) return false;
  playSound(SoundBack);
  return true;
}
static __attribute__((noinline)) bool closed() { return confirmed() || backed(); }
static __attribute__((noinline)) int stepChoice(int chosen, int count) {
  if (justPressed(UP_BUTTON | DOWN_BUTTON)) playSound(SoundCursor);
  if (justPressed(DOWN_BUTTON)) chosen++;
  if (justPressed(UP_BUTTON)) chosen += count - 1;
  return chosen % count;
}

#include "Strips.h"
static void skipHint() {
  if (held < SkipTime) return;
  hint(PromptStamp, PromptSkip + (leads.who[1] == Sable));
  noClip();
}
static void drawScene() {
  if (scene == AWScene::Map) return drawMap();
  sent();   // the last picture is on the wire until here
  if (scene == AWScene::Black) fillRect(0, 0, WIDTH, HEIGHT, Black);
  else if (scene == AWScene::Story) drawStory();
  else if (scene >= AWScene::Menu) drawMenu();
  else drawBattle();
}

// A card opens: the map gets dark but for the selected unit (unit) or altogether. The other screens stay as they are.
static void openCard(bool unit) {
  cardHit = true;
  if (scene == AWScene::Map) spot = unit ? selSide * MaxUnits + selUnit + 1 : NoUnit;
}
enum : uint8_t { OLoad, OAttack, OCapture, OUnload, OFortify, OSkip, OMove, OSignal, OReturn };   // the orders and their places
// A list of strips to pick from. The options are the texts of `list` whose bit is set in `shown`, `number` goes in front of the first one.
// B picks: returns the text's place in the list. A: -1. title 0: none.
static void sceneColors();
static void explainColors();
static void explain();
// The boxes have the light color of the units' accents, 2 for player 1 and 15 for player 2. Sable's units are white, its boxes gray: while one is open the accents are gray too.
static __attribute__((noinline)) void boxColor(bool open) {
  if (scene != AWScene::Map || leads.who[match.side] != Sable) return;
  sent();
  gfx_pal[match.side ? 15 : 2] = open ? SableGray : 0xFFFF;
  gfx_setPalette(gfx_pal, 16);
}
static int8_t showBox(AWText title, const AWText *list, uint8_t shown, uint8_t number = 0, int skill = 0) {   // skill: the picture for a text 0
  InRoom<Room_map> in;   // for all the pictures
  AWStrips s = {};
  uint8_t at[8];
  const bool locked = skill && leads.charge[match.side] < FullCharge;   // ULTIMATE is always there and tells what it does, B needs the full bar
  if (title) s.title = textPlace(title);
  for (int i = 0; i < 8; i++) if (shown >> i & 1) {
    at[s.count] = i;
    s.add(!list[i] ? skill + (locked ? int(LockedLabel) - int(SkillLabel) : 0) : scene > AWScene::Story ? MenuAnswers + i * LabelSize : label(list[i]) + (number && !i ? number * LabelSize : 0));   // N LEFT: a picture for each number
  }
  s.x = scene == AWScene::Story && !title ? StoryX : 57;
  const int y = skill ? 107 - s.height() : (scene == AWScene::Map ? 70 : scene == AWScene::Story ? 54 : 66) - s.height() / 2;
  boxColor(true);
  if (skill) explainColors();
  int8_t pick = -1;
  openCard(false);
  while (true) {
    drawScene();
    cardHit = false;
    s.draw(y);
    const bool ultimate = skill && at[s.chosen] == 1;
    if (ultimate) explain();
    nextPicture();
    if (ultimate ? locked : !number && list[at[s.chosen]] == TX(LOCA_unitsLeft)) { if (justPressed(B_BUTTON)) playSound(SoundMiss); }   // 0 LEFT does nothing: fast presses of B start nothing (user, 2026-12-27)
    else if (confirmed()) { pick = at[s.chosen]; break; }
    if (backed()) break;
    const int was = s.chosen;
    s.chosen = stepChoice(was, s.count);
    if (s.chosen != was) { cardHit = true; if (scene == AWScene::Story) drawAll = true; }
  }
  if (skill) { sent(); sceneColors(); }
  else boxColor(false);
  spot = 0;
  if (y < BarH) barDrawn = false;   // its first strip stood over the top bar
  return pick;
}
// The answers of every question, and the orders (unitMenu).
const AWText noYes[] = { TX(LOCA_no), TX(LOCA_yes), TX(LOCA_no) };   // noYes + 1: YES, NO (the buy box)
static __attribute__((noinline)) bool isYes(AWText text) { return showBox(text, noYes, 3) == 1; }

// One line on a band across the screen, B or A closes it. unit: with the selected unit on it, away from where it stands. A map's goal has nobody.
static void newColors(int n);
static void leadBand(int who, int say);
static void band(int y, int h, int film0, int in, int top, int unit) {   // in: the pictures before the 64 that go round. top: a stamp over each (2 blocks)
  InRoom<Room_map> room;
  int at = 0;
  wiping = top;   // its colors are not those of the top bar
  if (!top) boxColor(true);
  openCard(unit >= 0);
  do {
    if (at < in) cardHit = true;
    drawScene();
    cardHit = false;
    if (top) stamp(film0 + at * 9, 0, y, 16);
    film(film0 + at * (top ? 9 : 7) + top, y + top * 8, BandH);
    if (unit >= 0) unitPic(unit, beat(), 6, y + 13, 0);
    if (++at == in + 64) at = in;
    if (fogSweeping) fogSweep(FogPerBox);   // YOUR TURN on the map: the fog is worked out under the band
  } while (nextPicture(), !(closed()));
  if (top) { sent(); sceneColors(); }
  else boxColor(false);
  wiping = false;
  spot = 0;
}
static void dialog(AWText text, bool unit = false) {
  const int y = !unit ? 39 : unitY(selected()) + 12 - camY > 80 ? BarH + 2 : HEIGHT - 7 - BandH;
  band(y, BandH, BandFilm + textPlace(text) + army() * 448, 0, 0, unit ? selSide * KindCount + selected().kind() : -1);
}
// A turn begins: the leader slides in, larger than the band. Around it only the map's dark colors show, so the leader brings the others along.
static void turnBand(bool over) {   // over: the own ultimate of the last turn lasted until now
  if (const int who = leads.who[match.side]) {
    leadBand(who, match.side * 2 + (match.aiSide != NoAI));
    if (over) leadBand(who, 5);
    const int foe = skillOn(match.side ^ 1);   // two players: what the other one's skill does to this turn
    if (match.aiSide == NoAI && (1 << Twins | 1 << Sable) >> foe & 1) leadBand(foe, 4);
    return;
  }
  static const uint8_t face[] = { 0, 0, 1, 1, 2, 3, 4, 5, 6 };
  newColors(ColorsFace + face[leader()]);
  band(30, 66, TurnFilm + leader() * 76 * 9, 12, 2, -1);
}

// The wipe: black bars close in from the top and the bottom, about 6 rows each per picture (12 pictures, 0.24 s).
// Out: they meet in the middle. In: they open from black. The bars are only in what goes to the screen (shut, Bar.h): the new screen is drawn once, behind them.
static __attribute__((noinline)) void wipe(bool in) {
  wiping = true;
  if (scene == AWScene::Map) drawMap();   // all of it without the top bar. In: still behind black
  else if (in) battleRows(0, HEIGHT, 3);
  for (int step = 0; step < 12; step++) {
    sent();
    shut = in ? 66 - 6 * step : 6 * step + 6;
    nextPicture();
  }
  sent();
  if (!in) fillRect(0, 0, WIDTH, HEIGHT, Black);
  shut = 0;
  wiping = false;
}

// The two characters as one number: the colors that depend on them lie on the card for each pair (leadSets in tools/dxcard.py).
constexpr int PairCount = (Leads + 1) * (Leads + 1);
// In the story player 1 has the color of the mission's main character, also without its ultimate (user, 2026-12-27).
static __attribute__((noinline)) int pairOf() { return (match.mission ? Heroes[match.mission - 1] : leads.who[0]) * (Leads + 1) + leads.who[1]; }
// Another screen: closes to black, then takes the 16 colors of the new one from the card (tools/standin_colors.py, Sets). The map, the battle and the black
// screen have a set for each pair of characters.
// Every picture goes out in one set of colors, and the last ones in the old set are black: the change is never seen.
static __attribute__((noinline)) void sceneColors() {
  cardSeek(scene <= AWScene::Battle ? pairColors + pairOf() * 96 + uint8_t(scene) * 32 : palettes + uint8_t(scene) * 32);
  cardBytes((uint8_t *)gfx_pal, 32);
  gfx_setPalette(gfx_pal, 16);
}
static void newColors(int n) { AWPicture colors; memcpy(gfx_pal, colors.block(NewColors / 512 + n / 16) + n % 16 * 32, 32); gfx_setPalette(gfx_pal, 16); }
static __attribute__((noinline)) void enter(AWScene s) {
  if (s == scene) return;
  if (scene != AWScene::Black) wipe(false);
  scene = s;
  sceneColors();
}

// ---- The turn ----

uint8_t winner;           // 1 player 1, 2 player 2, 3 a draw, Quit: the match is over
constexpr uint8_t Quit = 4;

static uint8_t readyUnits(uint8_t side) {
  int n = 0;
  AWUnit *u = &unitOf(side, 0);
  for (int i = match.unitCount[side]; i; i--, u++) n += !u->moved;
  return n;
}

// The battle scene (Battle.h), the menus and the story keep their state in the same bytes: only one of them shows.
struct AWFighter {
  uint8_t side, kind, health;
  uint8_t shields;    // cover of its tile + Fortify, 0 for planes (as in damage())
  int8_t dx;          // recoil and shake, toward the middle
  uint8_t back;       // the background
  uint16_t shown;     // how this half looks on screen (drawBattle)
};
struct AWBattle {
  AWFighter fighters[2];        // 0 left (attacker), 1 right (defender)
  uint8_t shotX;                // the shot in flight (255: none)
  uint8_t boomHalf, boomTime;   // a lost figure blows up
  uint8_t fxHalf, fxFrame;      // muzzle flash or sparks (255: none)
  uint8_t was[2];               // the health before the fight
  uint8_t bags;                 // the halves with sandbags, a bit each
};
struct AWList {          // the menu screen (Title.h)
  uint32_t screen;         // the finished screen behind it all, a place on the card
};
struct AWStory {
  int16_t camX, camY;     // the continent's part on screen: x in 2 pixel steps 0-320, y 0-256
  uint8_t faces[2];       // who stands left and right: cast * 4 + face, 255 nobody
  uint8_t speaker;        // the side whose box shows, 2 a card, 255 no box
  uint8_t typed, drawn;   // letters of the box shown so far, and those in the picture
  bool full;              // all of them show
  AWText box;             // the box's text, in front of it who speaks (boxByte)
  uint16_t open;          // the missions to pick, a bit each
  uint8_t chosen, shown;  // the mission under the cursor, 255 none, and the one in the picture
  uint8_t wave;           // the won flags' wave: pictures 0-95, see markBeat in Story.h
};
static union {
  AWBattle arena;
  AWStory story;
  AWList list;
};

static __attribute__((noinline)) uint8_t missionByte(int m, int field) { return cardPeek(storyMissions + 2 + m * MissionSize + field); }
static AWText missionText(uint8_t m, uint8_t field) { const int low = missionByte(m, field); return TX(storyText) + low + (cardByte() << 8); }

// The top bar into the screen buffer. Every 2 rows its strips lean 1 pixel to the left.
static __attribute__((noinline)) void paintBar() {
  // the strip in the light color of the side's character with black letters, its edge and lines white, the strips under it black with white letters (user, 2026-12-27)
  const int side = aiTurn ? match.side : viewer, cash = match.money[viewer] * 100, ready = aiTurn ? 0 : readyUnits(side);
  const uint8_t color = leads.who[side] == Sable ? 1 : side ? 15 : 2;   // Sable's is the gray of its menus, 2 and 15 are white on the map (boxColor)
  const AWText under = aiTurn ? TX(LOCA_enemyTurn) : TX(LOCA_ready);
  textWhite = false;
  bar.units = aiTurn || ready ? textWidth(under, ready ? 13 + numberWidth(ready) : 13) : 0;
  textBold = true;
  bar.cash = 120 - numberWidth(cash);
  bar.day = textWidth(TX(LOCA_day), 19 + numberWidth(match.day));
  bar.charge = !bar.head && leads.who[viewer] ? leads.charge[viewer] : 255;
  const bool full = bar.charge == FullCharge;   // white with black letters, else 6 steps that lean as the strip does
  for (int y = 0; y < BarH; y++) {
    uint32_t *w = (uint32_t *)gfx_fb + y * 16;
    const uint32_t all = y == BarDay - 1 || y == BarH - 1 ? 0 : 0x11111111;   // a black line below
    const int j = (y - BarDay) >> 1;
    if (y < BarDay) {
      barStrip(w, bar.day - 6 - (y >> 1), color * all, White * all & 0xFFFFF, false);
      barStrip(w, bar.cash - (y >> 1), color * all, White * all & 0xFFFFF0, true);
      continue;
    }
    if (bar.units) barStrip(w, bar.units - 6 - j, 0, 0, false);
    const uint32_t fill = full ? White * all : 0;
    if (bar.charge <= FullCharge) barStrip(w, 86 - j, fill, fill & 0xFFFFF0, true);
  }
  printGray = Black;
  printAt(4, 4, TX(LOCA_day));
  printNumber(printX, 4, match.day);
  printNumber(bar.cash + 5, 4, cash);
  fillRect(bar.day - 29, 1, 15, 1, White);
  fillRect(3, 13, 16, 1, White);
  fillRect(108, 13, 17, 1, White);
  if (full) { printGray = Black; printAt(96, 18, TX(LOCA_charged)); }
  textBold = false;
  printGray = White;
  printX = 4;
  if (ready) printNumber(4, 18, ready);
  if (bar.units) printAt(printX, 18, under);
  printGray = Black;
  if (bar.charge > FullCharge) return;
  static const uint8_t bolt[] = { 12, 6, 15, 12, 6, 2 };
  for (int i = 0; i < 6; i++) {
    uint32_t *w = (uint32_t *)gfx_fb + (i + 19) * 16 + 11;
    barBits(w, bolt[i], full ? Black : White);
    if (full) continue;
    const int lean = (5 - i) >> 1;
    const uint32_t all = 0x1EF7BDEF, lit = all & ((1u << bar.charge * 30 / FullCharge) - 1);   // 4 pixels each, 1 between
    barBits(w + 1, (all ^ lit) << lean, 8);
    barBits(w + 1, lit << lean, White);
  }
}

static __attribute__((noinline)) void heal(AWUnit &u, int hp) {
  hp += u.health;
  u.health = hp > FullHealth ? FullHealth : hp;
}

// At the start of a turn, from Arduwars 1.1: a capture with nobody on the building starts over,
// each own city pays 2000, a unit on an own building of its kind heals 1 (planes at airports, ships at
// shipyards, land units at the others), each own Assist heals the own units next to it by 1.
static __attribute__((noinline)) void earn(int side, int n) { n += match.money[side]; match.money[side] = min(n, 999); }
ROOM(turn, upkeep) static void upkeep() {
  int side = match.side, me = side + 1, pay = 0;
  for (int i = 0; i < buildingCount; i++) {
    readBuilding(i);
    AWBuilding &b = match.buildings[i];
    if (!unitOn(bldC, bldR)) b.capture = fullCapture(bldKind);
    if (b.owner != me) continue;
    if (bldKind == 1) pay += 20;
    uint8_t u = unitAt(side, bldC, bldR);
    if (u == 255) continue;
    AWUnit &on = unitOf(side, u);
    uint8_t kind = on.kind();
    uint8_t port = kind < FirstShip ? 3 : 4;   // planes heal at airports, ships at shipyards
    if (moveClass(kind) < 2 ? bldKind != 3 && bldKind != 4 : bldKind == port) heal(on, 1);
  }
  if (skillOn(side ^ 1) == Twins) {   // FUNNEL FUNDS: half of it, 4000 at most
    const int part = min(pay / 2, 40);
    pay -= part;
    earn(side ^ 1, part);
  }
  earn(side, pay);
  for (int a = 0; a < match.unitCount[side]; a++) {
    AWUnit &as = unitOf(side, a);
    if (as.kind() != Assist) continue;
    AWUnit *o = &unitOf(side, 0);
    for (int i = match.unitCount[side]; i; i--, o++)
      if (distance(as, *o) == 1) heal(*o, 1);
  }
}

#include "Leads.h"
#include "Charge.h"

// The map's reinforcements whose day has come arrive as the day starts (after the map's tiles, tools/mapconv.py:
// a count, then per unit its day, its side and the AWUnit). A taken tile or a full army: that one stays away.
// Side 2: that day the player 2 unit holding this tile stops holding (a dead one's tile is empty or free to move).
ROOM(turn, reinforce) static void reinforce() {
  const uint8_t *p = (const uint8_t *)(mapBlds + buildingCount);
  for (int n = *p++; n; n--, p += 2 + sizeof(AWUnit)) {
    int day = p[0], s = p[1];
    AWUnit u;
    memcpy(&u, p + 2, sizeof u);
    if (day != match.day) continue;
    if (s > 1) {
      uint8_t i = unitAt(1, u.c, u.r);
      if (i != 255) unitOf(1, i).seen = 0;
    } else if (match.unitCount[s] < MaxUnits && !unitOn(u.c, u.r)) unitOf(s, match.unitCount[s]++) = u;
  }
}

static void drawCells(int x, int y, int w, int h, int first, int how);

// Mission 16, SHORT CIRCUIT: every 4th day as player 1's turn starts, Pip hacks Orm on screens of its own (hack in tools/screens.py).
// A line runs over the signal, 32 columns, there and back. B stops it: on the middle 2 columns of the peak every Orm unit loses
// 3 health, on its other 6 one, none dies. Beside it or after 5 seconds: nothing. The peak stands in another place each time.
enum : uint8_t { HackAsk, HackMiss, HackHit, HackPower, HackCalm, HackRun };   // from HackRun on one for each block of time left, 1 to 10
constexpr int HackTime = 5 * PicturesPerSecond;
uint8_t hackPeak;   // the column left of the peak, 0-22
static int hackDamage(int column) {
  unsigned n = column - 1 - hackPeak;
  return n > 7 ? 0 : n == 3 || n == 4 ? 3 : 1;
}
// Finished screen n with its moving lines, x pixels to the right
ROOM(hack, hackScreen) static void hackScreen(int n, int x) { sent(); screenRows(HackStrip + (n * 64 + tick()) * 16, x, WIDTH); }
// The signal between the bands after t pictures, the line on pixel `line` of 96. lit: the columns of this damage are white, 9 none.
ROOM(hack, drawSignal) static void drawSignal(int t, int line, int lit) {
  // One band a picture, in turns: both take longer than the 20 ms of a picture, then the line would run slower
  const bool low = pictureCount & 1;
  clipY0 = low ? 96 : 8;
  clipY1 = low ? HEIGHT : 48;
  hackScreen(HackRun + (HackTime - 1 - t) / (HackTime / 10), 0);
  noClip();
  fillRect(0, 48, WIDTH, 36, Black);
  uint8_t noise = t >> 3;
  for (int i = 0; i < 32; i++) {
    noise = noise * 5 + 1 + i;
    int d = hackDamage(i), n = d ? 0x34577543 >> (i - 1 - hackPeak) * 4 & 15 : 1 + (noise >> 4) % 3;   // blocks high
    int color = d == lit ? White : d > 1 ? 14 : d ? Line : 5;
    for (int y = 77; n; n--, y -= 4) fillRect(1 + i * 4, y, 3, 3, color);
  }
  fillRect(line * 4 / 3, 48, 3, 34, White);
}
DOOR(hack, void, shortCircuit, (), ())
static void shortCircuitIn() {
  if (match.mission != 16 || match.day & 3) return;
  enter(AWScene::Story);
  do { hackScreen(HackAsk, 0); nextPicture(); } while (!confirmed());
  hackPeak = (hackPeak + 4 + (pictureCount & 15)) % 23;   // 4 columns or more from the last one
  hackScreen(HackRun + 9, 0);
  int t = 0, line, damage = 0;
  for (; t < HackTime; t++) {
    line = t * 9 / 5 % 192;
    if (line > 95) line = 191 - line;
    drawSignal(t, line, 9);
    nextPicture();
    if (!confirmed()) continue;
    damage = hackDamage(line / 3);
    for (int k = 0; k < 33; k++) { drawSignal(t, line, k & 8 ? 9 : damage); nextPicture(); }   // the line stands, what it hit blinks
    break;
  }
  for (int i = 0; i < match.unitCount[1]; i++) { AWUnit &u = unitOf(1, i); if (u.health > damage) u.health -= damage; }
  playSound(damage > 1 ? SoundDestroyed : damage ? SoundHit : SoundMiss);
  int moving = damage > 1 ? 40 : damage * 13;   // pictures: the screen shakes, Orm flickers under power
  for (int k = 0; k < 25 || !confirmed(); k++) {
    const bool shakes = k < moving;
    hackScreen(damage > 1 ? shakes && k / 10 & 1 ? HackCalm : HackPower : HackMiss + damage, shakes && k & 1 ? damage + 1 : 0);
    if (damage > 1 && k < 3) fillRect(0, 0, WIDTH, HEIGHT, White);
    nextPicture();
  }
  enter(AWScene::Map);
  refreshMap();
  wipe(true);
}

// On black: the PLAYER box (YOUR TURN or ENEMY TURN in 1 PLAYER), upkeep, the fog of the shown side,
// for the AI the enemy units it sees, then the shown side's view wipes in.
static void aiLook();   // AI.h
static void saveMatch();
DOOR(turn, void, startTurn, (), ())
static void startTurnIn() {
  // As in Arduwars 1.1: after the AI's turn the map stays (endTurn did not wipe) and YOUR TURN pops up on it.
  // Every other turn starts on black.
  bool onMap = scene == AWScene::Map;
#ifdef AWAI
  match.aiSide = match.side;   // test: the computer plays both sides
#endif
  uint8_t side = match.side, ai = match.aiSide, shown = ai ^ 1;   // shown: the side whose view shows
  bool hotSeat = ai == NoAI;
  if (hotSeat) shown = side;
  aiTurn = side == ai;
  if (skipping) drawAll = true;
  skipping = false;
  viewer = shown;
  const bool over = !aiTurn && LinesNext >> skillOn(side) & 1;
  leads.signal[side] = 0;   // the own skill of the last turn is over, the enemy no longer sees the units that signaled
  for (int i = 0; i < match.unitCount[side]; i++) unitOf(side, i).signaled = 0;
  saveMatch();   // the match as the turn starts
  upkeep();
  labCheck();
  if (!side) reinforce();   // as the day starts, before YOUR TURN
  if (onMap) {
    cursorShown = true;
    refreshMap();   // the top bar shows the new day under the card
    shortCircuit();
    fogSweepStart();
    refreshMap();   // the units stand ready again, the top bar shows the new day and money
  }
  if (!aiTurn) playSound(SoundTurn);
  turnBand(over);
  randomState += pictureCount;   // the damage roll depends on when B was pressed
  if (onMap) return;
  computeFog();
  if (aiTurn) {
    selSide = side;
    AWUnit *u = &unitOf(shown, 0);
    for (int i = match.unitCount[shown]; i; i--, u++) u->seen = 0;
    aiLook();
  }
  cursorShown = !aiTurn;
  int16_t *view = match.viewX + shown;   // viewY follows viewX (Match.h)
  camX = view[0];
  camY = view[2];
  updateMapView();
  scene = AWScene::Map;   // the black screen has the map's colors
  wipe(true);
}

static void endTurn() {
  if (match.side && match.day == 255) { winner = 3; return; }   // after 255 days: a draw
  if (!aiTurn && LinesOwn >> skillOn(match.side) & 1) { leadBand(leads.who[match.side], 5); refreshMap(); }   // it is over
  // The units that acted stand ready again, so the other player sees them as usual. Units inside a carrier
  // stay done: they do not count as ready.
  for (int i = 0; i < match.unitCount[match.side]; i++) unitOf(match.side, i).moved = inside(match.side, i);
  barDrawn = false;
  if (!aiTurn) {   // after the AI's turn the map stays, see startTurn
    match.viewX[match.side] = camX;
    match.viewY[match.side] = camY;
    enter(AWScene::Black);
  }
  match.side ^= 1;
  if (match.side == 0) match.day++;
  if (match.goal[0] == GoalDays && match.day >= match.goal[1]) { winner = 1; return; }   // a story mission: held out
  startTurn();
  talkDanger();
}

static __attribute__((noinline)) void centerOnUnit(AWUnit &u) { centerOn(u.c, u.r); }
static void refogUnit(AWUnit &u) { refog(u.c, u.r); }
static __attribute__((noinline)) void dropSelection() {
  turn = AWTurn::Free;
  rangeOn = arrowOn = false;
  cursorShown = true;
}

// The units inside the selected carrier come along from (c0, r0) to its tile.
static void moveCargo(uint8_t c0, uint8_t r0) {
  AWUnit &u = selected();
  for (int k = 0; (k = cargoAt(selSide, c0, r0, k)) != 255; k++) {
    AWUnit &in = unitOf(selSide, k);
    in.c = u.c;
    in.r = u.r;
  }
}

// A camera axis moves a quarter of the way to `to`.
static void follow(int &cam, int to) { cam += (to - cam) >> 2; }

// The selected unit walks along the arrow, 6 pictures per tile, the camera glides after it.
static void walkPath() {
  InRoom<Room_map> in;   // for all the pictures
  AWUnit &u = selected();
  walking = true;
  rangeOn = arrowOn = cursorShown = false;
  barDrawn = false;
  for (int i = 0; i < pathLength; i++) {   // a tile at a time, 6 pictures each
    uint8_t d = pathDir[i];
    u.facing = d;
    int dc = dirCR[d][0], dr = dirCR[d][1];
    uint8_t nc = u.c + dc, nr = u.r + dr;
    // drawn in the depth of whichever tile is further in front
    uint8_t wc = u.c, wr = u.r;
    if (d < 2) { wc = nc; wr = nr; }
    if (aiTurn && (skipping || isFog(nc, nr))) stopSound();   // nobody hears what nobody sees
    else playSound(SoundFoot + (unitSounds[u.kind()] >> 4));
    walkC = wc;
    walkR = wr;
    int sx = dc - dr, sy = dc + dr;
    int x0 = unitX(u), y0 = unitY(u), rise = liftAt(nc, nr) - liftAt(u.c, u.r), lift6 = 60;   // onto a bridge, hill or mountain: up bit by bit through the step, a 6th each picture
    for (int t = 1; t < 7;) {
      mapPicture();
      walkX = x0 + sx * 4 * t;
      lift6 += rise;
      walkY = y0 + 10 + sy * 2 * t - lift6 / 6;
      if (t++ == 6) { u.c = nc; u.r = nr; }
      follow(camX, walkX + 12 - WIDTH / 2);
      follow(camY, walkY + 18 - CenterY);
      updateMapView();
    }
  }
  walking = false;
  if (music.loop) stopSound();
  u.fortified = 0;   // walking leaves the sandbags behind
  setHigh(u);
  if (!unloading) moveCargo(startC, startR);   // out of a carrier: the other unit inside stays
  centerOnUnit(u);
  refreshMap();
}

// ---- Fights ----
constexpr int HitPictures = 20;   // of a hit on the map (mapHit)

#include "Battle.h"

// The camera glides a quarter of the way to tile (c, r) each picture.
static __attribute__((noinline)) void glideAxis(int &cam, int to) {
  int d = to - cam;
  if (!hurry() && uint16_t(d + 3) > 6) to = cam + (d >> 2);   // 4 pixels or more away
  cam = to;
}
static __attribute__((noinline)) bool glideTo(int x, int y) {   // false: it stands there, or at the camera's end
  const int wasX = camX, wasY = camY;
  glideAxis(camX, x);
  glideAxis(camY, y);
  updateMapView();
  return camX != wasX || camY != wasY;
}
static __attribute__((noinline)) void glideCam(int x, int y) { InRoom<Room_map> in; while (glideTo(x, y)) mapPicture(); }

// Unit i of a side leaves the map (it blew up in the battle scene).
// The units inside a carrier go down with it.
static void removeUnit(uint8_t side, uint8_t i) {
  if (!(side | i) && match.goal[0] == GoalEscort) winner = 2;   // the escorted unit (player 1's first) is gone, also inside a carrier
  uint8_t last = --match.unitCount[side];
  unitOf(side, i) = unitOf(side, last);
  moveBit(match.cargo[side], i, last);
}
static void destroyUnit(uint8_t side, uint8_t i) {
  AWUnit &u = unitOf(side, i);
  uint8_t c = u.c, r = u.r;
  removeUnit(side, i);
  for (uint8_t k; (k = cargoAt(side, c, r, 0)) != 255;) removeUnit(side, k);
  // the last unit is gone: the other side wins. Not in an escort mission: only the escort's arrival wins there.
  if (!match.unitCount[side] && match.goal[0] != GoalEscort) winner = 2 - side;
  refog(c, r);   // its sight is gone, or it no longer blocks the view
  refreshMap();
}

// Unit u turns toward tile (c, r), along the longer of the two grid distances (facing order of pathDir).
static void face(AWUnit &u, uint8_t c, uint8_t r) {
  int dc = c - u.c, dr = r - u.r;
  uint8_t f = 0;
  if (dc < 0) { dc = -dc; f = 2; }
  if (dr < 0) { dr = -dr; if (dr > dc) f = 3; }
  else if (dr > dc) f = 1;
  u.facing = f;
}

// The selected unit attacks enemy unit t. Units with reach 1 next to each other: a defender that lives
// hits back. The hits are rolled first, then the battle scene shows them, then lost units leave the map.
static void hurt(AWUnit &u, uint8_t hit) { u.health = hit >= u.health ? 0 : u.health - hit; }

// A held in the enemy's turn: no battle scene. The unit that is hit flashes on the map, over it stands the health it loses.
static __attribute__((noinline)) void mapHit(int h, const AWUnit &u) {
  const int lost = arena.fighters[h].health - u.health, x = unitX(u), y = unitTop(u);
  if (!lost || skipping) return;
  playSound(lost < 0 ? SoundBuy : u.health ? SoundHit : SoundDestroyed);
  for (int k = HitPictures; k && !skipping; k--) {
    flash = k & 4 ? &u - match.units[0] + 1 : 0;
    drawMap();
    fillRect(x - camX + 3, y - camY - 11, 18, 11, Black);
    textWhite = true;
    printCharAt(x - camX + 6, y - camY - 9, lost < 0 ? '+' : '-');
    printNumber(printX, printY, abs(lost));
    textWhite = false;
    skipHint();
    nextPicture();
  }
  flash = 0;
}
static void fight(uint8_t t) {
  InRoom<Room_map> in;   // for all the pictures
  uint8_t enemy = selSide ^ 1;
  AWUnit &a = selected(), &d = unitOf(enemy, t);
  face(a, d.c, d.r);
  d.facing = a.facing ^ 2;   // the other way
  a.moved = 1;
  rangeOn = cursorShown = false;
  setFighter(0, selSide, a);
  setFighter(1, enemy, d);
  refreshMap();   // they face each other, with the health before the fight
  uint8_t hit = rollDamage(damage(a, d));
  hurt(d, hit);
  if ((hit = hitBack(d, a))) hurt(a, rollDamage(hit));
  d.fortified = 0;   // the first hit breaks the sandbags
  if (a.health < arena.fighters[0].health) a.fortified = 0;
  if (!battle(a.health, d.health)) {
    mapHit(1, d);
    mapHit(0, a);
  }
  const int d0 = d.health;   // the unit may be another one after this
  if (!d0) {
    destroyUnit(enemy, t);
    if (skillOn(selSide) == Pip) {   // SPARE PARTS: 3 health back for a unit destroyed
      arena.fighters[0].health = a.health;
      heal(a, 3);
      mapHit(0, a);
    }
  }
  const bool gone = !a.health;
  if (gone) destroyUnit(selSide, selUnit);
  refreshMap();
  if (!d0) talk(enemy, TalkLost);
  if (gone) talk(selSide, TalkLost);
}

// The selected unit shoots cracked wall i, the RAM drives into it: a burst, a fireball, stones fly, the ground shakes, then smoke over the debris that all can pass.
static __attribute__((noinline)) void breakWall(int i) {
  InRoom<Room_map> in;   // for all the pictures
  AWUnit &u = selected();
  const int c = crackAt(i)[0], r = crackAt(i)[1] & 31;
  auto fall = [&]() { kept.broken |= 1 << i; setCracks(); };
  face(u, c, r);
  u.moved = 1;
  rangeOn = cursorShown = false;
  if (!skipping && !(aiTurn && isFog(c, r))) {
    static const int8_t fly[8][2] = { { -7, 6 }, { 6, 7 }, { -3, 9 }, { 3, 8 }, { -10, 4 }, { 9, 4 }, { 1, 10 }, { -5, 3 } };   // each stone's speed: to the right, up
    const int x = tileX(c, r) + 24, y = tileY(c, r) + 18, dx = x - unitX(u) - 12, dy = y - unitTop(u) - 12, homeY = camY, far = max(abs(dx), 2 * abs(dy));
    const bool ram = u.kind() == Ram;
    auto blast = [&](int n, int px, int py) { for (int h = 0; h < 2; h++) drawThing(SmallTag + SmallBlast + n * 2 + h, (px - camX - 24) & ~1, py - camY - 24, 0); };
    if (!ram) playSound(SoundGun + (unitSounds[u.kind()] & 15));
    walkC = u.c; walkR = u.r;
    for (int t = -8; t < 46 && !skipping; t++) {   // it hits at 0
      if (!t) playSound(SoundBoom);
      if (t == 5) fall();
      walking = ram && t < 8;
      const int near = (t < 0 ? t + 8 : 8 - t) * 2;   // how far the RAM is on its way, in 16ths
      walkX = unitX(u) + dx * near / 24; walkY = unitY(u) + dy * near / 24;
      flash = t >= 0 && t < 3 ? CrackFlash + i : 0;
      camY = homeY + (t >= 0 && t < 14 ? (t & 2) - 1 : 0);
      drawMap();
      if (t < -3 && !ram) blast(0, x - dx + dx * 14 / far, y - dy + dy * 14 / far);   // at the gun
      if (t >= 0) {
        if (t < 3) blast(0, x, y);
        else if (t < 13) blast(1, x, y - 2);
        else if (t < 32) blast(t < 24 ? 2 : 3, x, y - 2 - (t - 13) / 2);
        for (int k = 0; k < 8; k++) {
          const int px = x + fly[k][0] * t / 7, py = y - fly[k][1] * t / 3 + t * t / 12;
          if (t > 2 && py < y + 6 + 2 * k) drawThing(SmallTag + SmallBlast + 8 + k % 3, (px - camX) & ~1, py - camY, 0);
        }
      }
      if (aiTurn) skipHint();
      nextPicture();
    }
    walking = false;
    flash = 0;
    camY = homeY;
  }
  fall();
  refog(c, r);   // it no longer blocks the view
  refreshMap();
}

// Infantry on a building that is not its side's: the building loses the unit's health in capture
// points. At 0 it changes owner, the HQ ends the match. The unit hops on its tile meanwhile.
// A story mission: the selected unit is player 1's and stands on the goal building of a goal of this kind.
static __attribute__((noinline)) bool onGoal(uint8_t kind) {
  AWUnit &u = selected();
  return !selSide && match.goal[0] == kind && !dist(u.c, u.r, match.goal[1], match.goal[2]);
}

static void capture(uint8_t b) {
  InRoom<Room_map> in;   // for all the pictures
  static const uint8_t hop[12] = { 0, 2, 4, 5, 6, 6, 5, 4, 2, 0, 0, 0 };
  AWUnit &u = selected();
  u.moved = 1;
  walking = true;
  uint8_t c = u.c, r = u.r;
  walkC = c;
  walkR = r;
  walkX = unitX(u);
  int y0 = unitY(u);
  barDrawn = false;   // the first picture makes the draw list again
  for (int f = aiTurn && (skipping || isFog(c, r)) ? 36 : 0; f < 36;) {   // the AI in the fog: no hop
    mapPicture();
    if (f % 12 == 9) playSound(SoundHop);   // lands
    walkY = y0 - hop[f++ % 12];
    updateMapView();
  }
  walking = false;
  barDrawn = false;
  AWBuilding &bd = match.buildings[b];
  readBuilding(b);
  const int points = u.health << (bldKind && skillOn(selSide) == Vree);   // FORECLOSURE: twice as many, not on an HQ
  if (points < bd.capture) { bd.capture -= points; return; }
  bd.owner = selSide + 1;
  bd.capture = fullCapture(bldKind);
  if ((!bldKind && (selSide || match.goal[0] != GoalEscort)) || onGoal(GoalTake)) { winner = selSide + 1; return; }
  refogUnit(u);
  if (aiTurn) { aiLook(); return; }
  updateMapView();
  playSound(SoundCaptured);
  dialog(TX(LOCA_captured), true);
}

// UNLOAD: the next unit inside the carrier on (c, r) gets out, a move of one tile (unloading, see floodRange).
// The one after it follows at once. B on the carrier or A puts a unit back in and ends it. Returns false when nobody is left inside.
static bool unloadFrom(uint8_t c, uint8_t r) {
  uint8_t k = cargoAt(selSide, c, r, 0);
  if (k == 255) return false;
  clearBit(match.cargo[selSide], k);
  selUnit = k;
  startFortified = false;
  unloading = true;
  floodRange();
  turn = AWTurn::Selected;
  arrowOn = false;
  cursorShown = true;
  refreshMap();
  return true;
}

// ---- The orders card ----

#include <math.h>
#include "Orders.h"

// After the walk (or staying): ATTACK when a target is in reach, CAPTURE for infantry on a building
// of another owner, UNLOAD for a carrier with units inside, WAIT (FORTIFY for a land unit that stayed
// and has no sandbags yet), UNDO (takes the move back). On an own carrier: LOAD, UNDO. A unit that got out of a carrier: WAIT.
// After an ambush: no CAPTURE, no UNDO. No UNDO either when the walk
// uncovered an enemy.
DOOR(hack, void, unitMenu, (bool ambushed), (ambushed))
static void unitMenuIn(bool ambushed) {
  AWUnit &u = selected();
  int carrier = match.unitCount[selSide];   // the own carrier the unit walked onto, -1 none
  while (carrier-- && (carrier == selUnit || inside(selSide, carrier) || distance(u, unitOf(selSide, carrier))));
  bool boarding = carrier >= 0;
  bool canFortify = !boarding && !unloading && !dist(u.c, u.r, startC, startR) && moveClass(u.kind()) < 2 && !u.fortified;
  int b = toTake(u);
  bool canCapture = !boarding && !unloading && !ambushed && b != 255;
  bool canCancel = !ambushed && !unloading && !uncovered();
  // An enemy next to the unit is always seen: clear its fog now (the fog waits while the menu is open),
  // so it shows before ATTACK. uncovered() above still saw it fogged, so UNDO stays off.
  for (int i = 0; i < enemyCount(); i++) { AWUnit &e = enemy(i); if (distance(u, e) == 1) setFog(e.c, e.r, false); }
  refreshMap();
  while (true) {
    rangeOn = arrowOn = cursorShown = false;
    int shown = 1 << OLoad;
    if (!boarding) {
      shown = canFortify ? 1 << OFortify : u.fortified ? 1 << OSkip : 1 << OMove;   // a walk clears Fortify
      if (!unloading) {
        if (hasTarget()) shown |= 1 << OAttack;
        if (canCapture) shown |= 1 << OCapture;
        if (!ambushed && !dist(u.c, u.r, startC, startR) && canSignal()) shown |= 1 << OSignal;   // it has not moved
        if (loadOf(selSide, u.c, u.r)) shown |= 1 << OUnload;
      }
    }
    if (canCancel) shown |= 1 << OReturn;   // takes the move back
    boxColor(true);
    int o = boarding && unloading ? OLoad : orderCard(shown);   // back inside: no box
    boxColor(false);
    if (o == OAttack) {
      if (placeTarget < WallTarget) fight(placeTarget); else breakWall(placeTarget - WallTarget);
      break;
    }
    if (o == OCapture) {
      capture(b);
      break;
    }
    if (o == OSignal) {
      signalNow();
      break;
    }
    if (o == OUnload) {
      u.moved = 1;
      unloadFrom(u.c, u.r);
      return;
    }
    if (o == OReturn) {
      // Cancel: back to where it stood, the selection drops (A is the fast pan on the map, as in Arduwars 1.1).
      uint8_t c = u.c, r = u.r;
      refog(startC, startR);
      refog(c, r);
      u.c = startC;
      u.r = startR;
      u.fortified = startFortified;
      if (!boarding) moveCargo(c, r);
      setHigh(u);
      centerOnUnit(u);
      break;
    }
    u.moved = 1;
    if (canFortify) u.fortified = 1;
    if (boarding) setBit(match.cargo[selSide], selUnit);
    break;
  }
  bool again = unloading && !boarding;   // a unit got out: the next one inside a LANDER may follow
  unloading = false;
  dropSelection();
  if (again && unloadFrom(startC, startR)) { centerOnUnit(selected()); updateMapView(); return; }
  refreshMap();   // done look, sandbags, a returned or boarded unit
}

// The shop of an own workshop, airport or shipyard with nobody on it: a dial with the units it sells on the left, as in the map picker, the chosen
// one in the middle with its price and specs on a card. B asks BUY? on the same card and buys (the unit waits until the next turn), A closes.
// Per shop (workshop, airport, shipyard): where its list starts in shopOrder (and the end). shopOrder: the unit kinds in the order the shops list them.
const uint8_t shopFirstOf[4] = { 0, 13, 17, 21 };
const uint8_t shopOrder[KindCount] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,  Airlift, 13, 14, 15,  20, Lander, 17, 18 };
static uint8_t shopFirst(int kind) { return shopFirstOf[kind - 2]; }
static __attribute__((noinline)) int shopCount(int kind) { return shopFirstOf[kind - 1] - shopFirst(kind); }
static __attribute__((noinline)) uint8_t shopUnit(int kind, int i) { return shopOrder[shopFirst(kind) + i]; }
// A bought unit of kind k on tile (c, r): it waits until the next turn.
static void addUnit(uint8_t side, uint8_t k, uint8_t c, uint8_t r) {
  uint8_t price = unitPrice[k];
  match.money[side] -= price;
  AWUnit &u = unitOf(side, match.unitCount[side]++);
  u = { c, r, k, FullHealth, 0, 1, 0, 0, 0 };   // moved: it waits
  setHigh(u);
  enemyHQ(side);   // it faces the enemy HQ
  face(u, bldC, bldR);
  refog(c, r);
}

// The side whose turn it is can buy a unit of kind k: the money and room in the army (MaxUnits).
static bool canPay(uint8_t k) { return unitPrice[k] <= match.money[match.side] && match.unitCount[match.side] < MaxUnits; }
// The groups on the wheel, LEFT and RIGHT go from one to the next: a bit where each starts in shopOrder. Their names: tools/shophead.py. No tables, they would take RAM
constexpr uint32_t GroupStarts = 1 | 1 << 5 | 1 << 8 | 1 << 10 | 1 << 13 | 1 << 15 | 1 << 17;
static bool startsGroup(int i) { return GroupStarts >> i & 1; }
static __attribute__((noinline)) int groupAt(int i) { int g = -1; for (; i >= 0; i--) g += startsGroup(i); return g; }
static int slideLeft(int slide) { return (0xB63210 >> slide * 4 & 15) * 4; }   // how far the new group still has to slide in, a picture each. The same in tools/shophead.py
constexpr int SlideFar = 72;   // from one group's texts to the next one's, its units half of that
constexpr uint8_t DialX = 28, DialY = 74, DialTop = 11;   // the chosen unit's middle, the wheel's first row: above it are the top bar's strips
static void drawDial() { stamp(DialStamp + army() * 12, 0, DialTop, HEIGHT - DialTop); }
static __attribute__((noinline)) void dialUnits(int kind, int chosen, int turn, int shift) {
  if (shift > 28 || shift < -28) return;
  int count = shopCount(kind);
  setClip(0, DialTop, shift ? 32 : WIDTH, HEIGHT);   // the wheel's edge
  for (int d = shift ? -1 : -2; d <= (shift ? 1 : 2); d++) {   // round and round
    int p = d * 4 + turn, far = p < 0 ? -p : p;
    int y = far * 9, x = DialX - y * y / (150 - y / 2) + shift;   // about a circle
    y = p < 0 ? DialY - y + far / 2 : DialY + y;   // the upper ones a bit lower: the group's strip is above them
    int u = shopUnit(kind, (chosen + d + 2 * count) % count);
    if (far) unitPic(match.side * KindCount + u, 0, (x - 12) & ~1, y - 12, canPay(u) ? 0 : HowDone);
  }
  noClip();
}
static void nearNames(int kind, int chosen, int shift) {
  const int count = shopCount(kind);
  setClip(shift ? 34 : 0, 0, WIDTH, HEIGHT);
  for (int i = 0; i < 2; i++) stamp(NearStamp + shopUnit(kind, (chosen + (i ? 1 : count - 1)) % count) * 2, 32 + shift, i ? 106 : 32, 12);
  noClip();
}
static int shopPicture(int k) { return ShopStamp + (((k * 2 + army()) * 3 + (match.unitCount[match.side] >= MaxUnits ? 2 : !canPay(k))) * 64 + tick()) * 5; }
// The texts of unit k's strips go, those of the new one come: to the left (way 1) or to the right (-1), `left` to go. The strips stay.
static void slideStrips(int now, int old, int way, int left) {
  for (int pass = 0; pass < 2; pass++) {   // one card picture after the other
    AWPicture rows;
    const int picture = BakeBlock + shopPicture(pass ? now : old), move = way * (SlideFar * !pass - left) / 2;
    for (int j = 3; j < 47; j++) {
      if (j == 20 || j == 21) continue;   // between the white strip and the black one
      const uint8_t *row = rows.block(picture + j / 10) + j % 10 * StampWide;
      uint8_t *p = (uint8_t *)gfx_fb + (50 + j) * GFX_FB_STRIDE;
      const int from = j < 8 ? 32 : j < 28 ? 30 : 28;
      for (int i = from; i < 64; i++) {
        const int at = i + move;
        if (at >= from && at < 64) p[i] = row[at - 16];
        else if (!pass) p[i] = j < 20 ? 0x99 : 0;
      }
    }
  }
}
static void drawShopStrips(int kind, int chosen, int ask) {   // a picture per unit: its name, price and values. Without the money or room another one
  const int k = shopUnit(kind, chosen);
  if (!ask) return stamp(shopPicture(k), 32, 50, 49);
  AWStrips s = {};
  s.title = BuyStamp + k * 2;
  for (int i = 0; i < 2; i++) s.add(LabelStamp + army() * LabelLook + BuyLabel + i * LabelSize);
  s.chosen = ask - 1;
  s.x = 49;
  s.draw(49);
}
static void shop(uint8_t kind) {
  int count = shopCount(kind), step = 255, turn = 0, ask = 0, slide = 0, way = 1, old = 0;   // slide: the pictures until the new group stands
  const int first = shopFirst(kind);
  bool dirtyDial = false;   // to draw
  int chosen = 0;
  bar.head = 1;
  barDrawn = false;
  boxColor(true);
  uint16_t &red = gfx_pal[match.side ? 14 : 15];   // the other army's light color, not seen in here: red for "you can not", whatever the characters' colors are
  const uint16_t was = red;
  red = 0xE986;
  gfx_setPalette(gfx_pal, 16);
  openCard(false);
  bool slid = false;   // the new group slides, or it just stands
  while (true) {
    if (slid && !cardHit) {   // only what changes, a whole picture takes too long: the map under the neighbors' names, the wheel behind the units
      cardHit = true;
      for (int y = 32; y < 128; y += 74) {
        setClip(0, y, WIDTH, y + 12);
        drawMap();
        drawDial();
        noClip();
        fillRect(0, y < 50 ? 28 : 97, 32, 26, Black);
      }
      setClip(0, 52, WIDTH, slide ? 55 : 95);   // the arrow above the ring, at the end the ring too
      drawDial();
      noClip();
      cardHit = false;
    }
    else drawMap();
    int k = shopUnit(kind, chosen);
    bool pay = canPay(k);
    const int left = slideLeft(slide), come = way * left, go = way * (left - SlideFar);   // where the new group is, and the old one
    const bool all = cardHit || dirtyDial;   // on a clean map
    if (all || slid) dirtyDial = true;
    cardHit = false;
    if (dirtyDial) {
      bar.head = 1 + (groupAt(first + chosen) * 2 + (way > 0)) * 6 + slide;
      if (all) { drawDial(); barDrawn = false; }
      else { setClip(0, BarDay, WIDTH, BarH); shopHead(); noClip(); }
      if (slide) dialUnits(kind, old, 0, go / 2);
      dialUnits(kind, chosen, turn, come / 2);
      step = 255;
      if (!ask) {
        if (slide) nearNames(kind, old, go);
        nearNames(kind, chosen, come);
      }
    }
    if (slide && !all) slideStrips(k, shopUnit(kind, old), way, left);
    else drawShopStrips(kind, chosen, ask);
    const int now = pay && !turn && !slide ? pictureCount >> 3 & 7 : 0;
    if (step != now) {   // the chosen unit moves
      step = now;
      drawDisc(DialX, DialY, 15, Light);
      setClip(DialX - 12, DialY - 13, DialX + 14, DialY + 14);
      auto unit = [&](int k, int x) { unitPic(match.side * KindCount + k, step, DialX - 12 + (x & ~1), DialY - 12 + turn * 9, canPay(k) ? 0 : HowDone); };
      if (slide) unit(shopUnit(kind, old), go / 2);
      unit(k, come / 2);
      noClip();
    }
    dirtyDial = turn;
    slid = slide;
    if (slide) slide--;
    if (turn) turn += turn < 0 ? 1 : -1;
    nextPicture();
    if (backed()) {
      if (!ask) break;
      ask = 0;
      cardHit = true;
    }
    else if (pay && confirmed()) {
      if (ask == 1) { addUnit(match.side, k, cursorC, cursorR); playSound(SoundBuy); break; }
      slide = 0;
      ask = !ask;   // BUY? YES, NO: YES is the default (user, 2026-12-01)
      cardHit = true;
    }
    else if (justPressed(UP_BUTTON | DOWN_BUTTON)) {
      cardHit = true;
      if (ask) { ask = 3 - ask; playSound(SoundCursor); }
      else {
        chosen = stepChoice(chosen, count);
        turn = justPressed(DOWN_BUTTON) ? 3 : -3;
        slide = 0;
      }
    }
    else if (!ask && justPressed(LEFT_BUTTON | RIGHT_BUTTON)) {   // the next group, from its first unit on
      const bool right = justPressed(RIGHT_BUTTON);
      int to = chosen;
      if (right) { do to = (to + 1) % count; while (!startsGroup(first + to)); }
      else {
        while (!startsGroup(first + to)) to--;
        to = (to + count - 1) % count;
        while (!startsGroup(first + to)) to--;
      }
      if (groupAt(first + to) != groupAt(first + chosen)) {
        old = chosen;
        chosen = to;
        way = right ? 1 : -1;
        slide = 5;
        slid = true;
        if (turn) cardHit = true;
        turn = 0;
        playSound(SoundCursor);
      }
    }
  }
  red = was;
  gfx_setPalette(gfx_pal, 16);
  boxColor(false);
  spot = bar.head = 0;
  refreshMap();
}

// ---- The save ----

// The match in one block of the card: AWKept as it is.
// A unit's health sits in the 3 free bits of its kind and in the place of `high`, which its tile tells (setHigh).
// AWSAVE.BIN has two blocks, written in turn: when the power goes in the middle of a save, the one before is still there.
// A block: the sum of what follows (4 bytes), which save it is (1 byte, counts up), the match.
constexpr uint8_t SaveVersion = 12;   // another one after every change of what is in it: older saves then do not count, but for 9 to 11 (loadMatch)
static_assert(sizeof kept <= 504, "the save must fit a block");
static uint8_t saveCount;   // the last save's number
static __attribute__((noinline)) uint32_t saveSum(const uint8_t *b, int version) {
  uint32_t s = version;
  for (int i = 4; i < 512; i++) s = s * 33 + b[i];
  return s;
}
static uint8_t savedVersion;   // of the block savedAt found
static const uint8_t *savedAt(int i) {   // 0: no good save there
  const uint8_t *b = cardBlock(SaveBlock + i);
  for (savedVersion = SaveVersion; savedVersion >= 9; savedVersion--) if (*(const uint32_t *)b == saveSum(b, savedVersion)) return b + 4;
  return nullptr;
}
static void saveMatch() {
  uint8_t *b = scratch();
  const uint8_t n = saveCount + 1;
  b[4] = n;
  memcpy(b + 8, &kept, sizeof kept);
  *(uint32_t *)b = saveSum(b, SaveVersion);
  if (saveWrite(n & 1, b)) saveCount = n;   // else the next save tries the same block again
  else cardRunCount = 0;                    // and the card starts anew
}
static bool loadMatch() {
  bool found = false;
  for (int i = 0; i < 2; i++) if (const uint8_t *p = savedAt(i)) if (!found || int8_t(*p - saveCount) > 0) {
    found = true;
    saveCount = *p;
    memcpy(&kept, p + 4, sizeof kept);
    if (savedVersion == 9) {   // from before Border Wall, the 5th of now 16 missions: the later ones and their maps move up. Wicket had the top bit
      wicket = storyWon >> 15;
      storyWon = (storyWon & 15) | (storyWon & 0x7FF0) << 1;
      if (match.mission > 4) { match.mission++; match.map++; }
    }
    if (savedVersion < 12) kept.easiest = kept.medals[0] = kept.medals[1] = 0;   // from before the medals: Easy, more is not known
    if (savedVersion < 11) match.map += (match.map >= 8) + (match.map >= 14) + (match.map >= 19);   // from before Lanes, Quarters and Vaults: the maps behind them move up
  }
  return found;
}

// A new match: money, start units and building owners from the map (loadMap). map: the map, + VsAI against the computer,
// StoryMission + a mission (against the computer, with its goal), or Continue (the saved match is in `match`).
static void startMatch(int map) {
  bool saved = map == Continue, vsAI = !saved && map & VsAI;
  int mission = 0;
  if (saved) map = match.map;
  else if (vsAI) map &= ~VsAI;
  else if (map >= StoryMission) { mission = map - StoryMission + 1; map = missionByte(mission - 1, MisMap); }
  memset(&match, 0, sizeof(match));
  undone = 0;
  kept.easiest = aiLevel;
  kept.talkDay = 0;
  kept.broken = 0;
  match.aiSide = NoAI;
  if (mission || vsAI) match.aiSide = 1;
  match.mission = mission;
  if (mission) {
    leads = {};
    leads.who[0] = Heroes[mission - 1];
    if (mission >= FoeSkills) leads.who[1] = Foes[mission - 1];
  }
  loadMap(map);
  match.day = 1;
  if (mission--) { missionByte(mission, MisGoal - 1); cardBytes(match.goal, 3); }
  if (saved) { loadMatch(); setCracks(); }   // over the start: loadMap set the start owners and views
  playTheme(cardPeek(missionThemes + match.mission) + 1);   // the game theme, or a story mission's battle
  winner = 0;
  turn = AWTurn::Free;
  startTurn();
  if (!saved && !match.mission && match.goal[0]) dialog(match.goalLine);   // a map's own win condition, over the map as the match starts
}

// End Turn box: "N LEFT" (0 LEFT when no unit can act, it stays chosen and does nothing), END TURN, UNDO TURN (the save of the turn's start, against the computer:
// on Easy always, on Normal once a match, on Hard never. LOCA_start: its strip lies there, dxcard.py), BACK, GIVE UP (asks GIVE UP BATTLE?, in story GIVE UP MISSION?). A works as BACK.
static void endTurnMenu() {
  static const AWText options[] = { TX(LOCA_unitsLeft), 0, TX(LOCA_endTurn), TX(LOCA_start), TX(LOCA_back), TX(LOCA_giveUp) };
  uint8_t ready = readyUnits(match.side);
  const int side = match.side;
  int8_t chosen = showBox(0, options, 53 | !!leads.who[side] << 1 | (match.aiSide != NoAI && aiLevel + undone < 2) << 3, ready, leads.who[side] ? SkillLabel + side * LabelSize : 0);   // BACK (4) and A (-1) close it
  if (chosen == 1) useSkill();
  if (chosen == 2) endTurn();
  if (chosen == 3 && isYes(TX(LOCA_undoAsk))) { const int day = kept.talkDay; loadMatch(); setCracks(); undone = 1; kept.talkDay = day; startTurn(); }   // it saves again, so Continue does not bring the undo back
  if (chosen == 5 && isYes(match.mission ? TX(LOCA_giveUpMission) : TX(LOCA_giveUpBattle))) winner = Quit;
  if (chosen == 0) {   // the first unit that can still act
    AWUnit *o = &unitOf(match.side, 0);
    while (o->moved) o++;
    centerOnUnit(*o);
    updateMapView();
  }
}

// The arrow goes to the cursor's tile now.
static void newPath() { buildPath(cursorC, cursorR); arrowNew = true; }

// Once per picture on the map.
static __attribute__((noinline)) void updateTurn() {
  uint8_t lastC = cursorC, lastR = cursorR;
  panCamera();
  updateMapView();
  if (turn == AWTurn::Selected && (cursorC != lastC || cursorR != lastR)) {
    newPath();
  }
  if (zoneOn()) { if (closed()) { rangeOn = false; selSide = match.side; } return; }
  if (unloading && backed()) { unitMenu(false); return; }   // A: the unit stays inside
  if (!justPressed(B_BUTTON)) return;
  if (turn == AWTurn::Selected) {
    if (!cursorOn || !canStop(cursorC, cursorR)) return;
    playSound(SoundConfirm);
    bool ambushed = arrowOn && cutAtAmbush();
    AWUnit &u = selected();
    if (arrowOn && pathLength) {
      walkPath();
      refogUnit(u);   // the new view first
      refog(startC, startR);
    }
    // a map with an escort: the escorted unit (player 1's first) stops on the goal building
    if (!selUnit && onGoal(GoalEscort)) { winner = 1; return; }
    updateMapView();
    if (ambushed) dialog(TX(LOCA_ambush), true);
    unitMenu(ambushed);
    return;
  }
  if (cursorOn) {
    uint8_t side = match.side, i = unitAt(side, cursorC, cursorR);
    if (i != 255 && !unitOf(side, i).moved) {
      playSound(SoundConfirm);
      selSide = side;
      selUnit = i;
      startFortified = unitOf(selSide, i).fortified;
      floodRange();
      turn = AWTurn::Selected;
      arrowOn = false;
      return;
    }
    if ((i = unitAt(side ^ 1, cursorC, cursorR)) != 255 && !isFog(cursorC, cursorR) && unitReach(unitOf(side ^ 1, i).kind())) {   // the strike zone of an enemy, until B or A (above). AIRLIFT and LANDER can not attack
      playSound(SoundConfirm);
      selSide = side ^ 1;
      selUnit = i;
      floodRange();
      return;
    }
    if (!unitOn(cursorC, cursorR)) {
      uint8_t b = buildingAt(cursorC, cursorR);
      if (b != 255 && ownerOf(b) == uint8_t(side + 1) && isShop(bldKind)) {
        shop(bldKind);
        return;
      }
    }
  }
  endTurnMenu();
}
