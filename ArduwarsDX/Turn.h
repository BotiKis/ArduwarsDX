#pragma once
// A turn, hot seat for 2 players on one device. Buttons: B confirms, A goes back.
// - Free cursor: B on an own unit that can still act selects it, B anywhere else opens End Turn.
// - Selected: the range and the arrow show. B on a tile in range walks there (or stays), then the unit
//   menu: Wait ends the unit's turn, Cancel (or A in the menu) puts it back and drops the selection. On the map A held pans faster.
// - End Turn: "N LEFT" jumps to a unit that can still act. END TURN wipes the map out, shows the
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
static bool wiping;   // the map opens or closes, or a leader slides in with other colors: without the top bar
// The enemy's turn with A held goes fast (hurry). After 2.5 seconds B Skip shows (skipHint): B, and the rest of the turn has no pictures at all.
constexpr uint8_t SkipTime = PicturesPerSecond * 5 / 2;
static uint8_t held;
static bool skipping;
static __attribute__((noinline)) bool hurry() { return aiTurn && (skipping || buttonsNow & A_BUTTON); }
constexpr int LinesOwn = 1 << Mira | 1 << Pip | 1 << Branka | 1 << Vree | 1 << Orm, LinesNext = 1 << Twins | 1 << Sable;   // the ultimates of the own turn, and those through the enemy's
static uint8_t patched;   // PATCH UP is over at once: so many pictures its lines still run
static void nextPicture() {
  musicWork();
  glints(true);
  barOn = scene == AWScene::Map && !wiping;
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
  pictureCount++;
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

// A text from the SD card (fxdata/loca.txt) at x, y.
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

// A title: bold, olive.
static __attribute__((noinline)) int titleWidth(AWText text) { textBold = true; int w = textWidth(text, 0); textBold = false; return w; }
static __attribute__((noinline)) void printTitle(int x, int y, AWText text) {
  textBold = true;
  printGray = Pine;
  printAt(x, y, text);
  printGray = Black;
  textBold = false;
}

// The digits of n into p, at least `digits` of them. Returns the place after the last one.
static char *copyNumber(char *p, int n) {
  if (n > 9) p = copyNumber(p, n / 10);
  *p++ = '0' + n % 10;
  return p;
}

static void printNumber(int x, uint8_t y, int n) {
  printX = x;
  printY = y;
  char digits[5];
  char *end = copyNumber(digits, n);
  for (char *p = digits; p < end; p++) printChar(*p);
}

// A number that ends at `right`.
static __attribute__((noinline)) void printRight(int right, uint8_t y, uint16_t n) {
  for (uint16_t v = n; v; v /= 10) right -= *letter('0' + v % 10);
  printNumber(n ? right : right - 5, y, n);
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
static __attribute__((noinline)) int stepChoice(int chosen, int count) {
  if (justPressed(UP_BUTTON | DOWN_BUTTON)) playSound(SoundCursor);
  if (justPressed(DOWN_BUTTON)) chosen++;
  if (justPressed(UP_BUTTON)) chosen += count - 1;
  return chosen % count;
}

static char *copyText(char *p, AWText text);
#include "Strips.h"
static void skipHint() {
  if (held < SkipTime) return;
  hint(PromptStamp, PromptSkip);
  noClip();
  grow(over, 48, HintTop, WIDTH, HEIGHT);
}
static void drawScene() {
  sent();   // the last picture is on the wire until here
  if (scene == AWScene::Map) drawMap();
  else if (scene == AWScene::Black) fillRect(0, 0, WIDTH, HEIGHT, Black);
  else if (scene == AWScene::Story || scene == AWScene::Roll) drawStory();
  else if (scene >= AWScene::Menu) drawMenu();
  else drawBattle();
}

// A card opens: the map gets dark but for the selected unit (unit) or altogether. The other screens stay as they are.
static void openCard(bool unit) {
  cardHit = true;
  if (scene != AWScene::Map) return;
  sent();
  spot = unit ? selSide * MaxUnits + selUnit + 1 : NoUnit;
  if (drawAll) { drawMap(); nextPicture(); cardHit = true; return; }   // all of it dark in a picture of its own, the card comes in the next one
  darken(0, HEIGHT);
  if (!unit) return;
  AWUnit &u = selected();
  int x = unitX(u), y = unitY(u);
  redrawPart({ x - 1, y - PlaneLift, x + 25, y + 25, 0 });
  noClip();
}
static void growCard(const AWCard &c, AWRect &r, int dx, int dy) { grow(r, dx + c.x - 1, dy + c.y - 7, dx + c.x + c.w + 1, dy + c.y + c.h + 7); }
// It goes in one go, the rest of the map gets bright bit by bit.
static void closeCard(const AWCard &c) {
  spot = 0;
  if (scene != AWScene::Map) return;
  sent();
  AWRect r = { 0, 0, 0, 0, 0 };
  none(r);
  growCard(c, r, camX, camY);
  redrawPart(r);
  noClip();
  growView(later);
}

static void viewAgain() { redrawPart({ camX, camY, camX + WIDTH, camY + HEIGHT, 0 }); noClip(); }
const AWCard WholeView = { 1, 7, WIDTH - 2, HEIGHT - 14, 0, 0 };
enum : uint8_t { OLoad, OAttack, OCapture, OUnload, OFortify, OSkip, OMove, OSignal, OReturn };   // the orders and their places
extern const AWText orders[];
// A list of strips to pick from. The options are the texts of `list` whose bit is set in `shown`, `number` goes in front of the first one.
// B picks: returns the text's place in the list. A: -1. title 0: none.
static void loadColors(uint32_t at);
static void explainColors();
static void explain();
// The boxes of player 2 have the light color of its units' accents. Sable's units are white, its boxes gray: while one is open the accents are gray too.
static __attribute__((noinline)) void boxColor(bool open) {
  if (scene != AWScene::Map || !match.side || leads.who[1] != Sable) return;
  sent();
  gfx_pal[15] = open ? charTints[Sable - 1][1] : 0xFFFF;
  gfx_setPalette(gfx_pal, 16);
}
static int8_t showBox(AWText title, const AWText *list, uint8_t shown, uint8_t number = 0, int skill = 0) {   // skill: the picture for a text 0
  AWStrips s = {};
  uint8_t at[8];
  if (title) s.title = textPlace(title);
  for (int i = 0; i < 8; i++) if (shown >> i & 1) {
    at[s.count] = i;
    s.add(!list[i] ? skill : label(list[i]) + (number && !i ? number * LabelSize : 0));   // N LEFT: a picture for each number
  }
  s.x = scene == AWScene::Story && !title ? StoryX : 57;
  const int y = (skill ? 67 : scene == AWScene::Map ? 70 : scene == AWScene::Story ? 54 : 66) - s.height() / 2;
  const bool locked = skill && leads.charge[match.side] < FullCharge;   // ULTIMATE is always there and tells what it does, B needs the full bar
  boxColor(true);
  if (skill) { s.chosen = locked && at[0] == 1; explainColors(); }
  int8_t pick = -1;
  openCard(false);
  cardHit = true;
  while (true) {
    drawScene();
    if (cardHit && scene == AWScene::Map) viewAgain();
    cardHit = false;
    s.draw(y);
    const bool ultimate = skill && at[s.chosen] == 1;
    if (ultimate) explain();
    if (scene == AWScene::Map) over = { 0, 0, WIDTH, HEIGHT, 0 };   // the map leaves it alone
    nextPicture();
    if (ultimate && locked) { if (justPressed(B_BUTTON)) playSound(SoundMiss); }
    else if (confirmed()) { pick = at[s.chosen]; break; }
    if (backed()) break;
    const int was = s.chosen;
    s.chosen = stepChoice(was, s.count);
    if (s.chosen != was) { cardHit = true; if (scene == AWScene::Story) drawAll = true; }
  }
  if (skill) { sent(); loadColors(palettes + uint8_t(scene) * 32); }
  else boxColor(false);
  closeCard(WholeView);
  return pick;
}
// The answers of every question, and the orders (unitMenu).
const AWText noYes[] = { TX(LOCA_no), TX(LOCA_yes), TX(LOCA_no) };   // noYes + 1: YES, NO (the buy box)
extern const AWText orders[] = { TX(LOCA_load), TX(LOCA_attack), TX(LOCA_capture), TX(LOCA_unload), TX(LOCA_fortify), TX(LOCA_skipTurn), TX(LOCA_moveOrder), 0, TX(LOCA_return) };

// One line on a band across the screen, B or A closes it. unit: with the selected unit on it, away from where it stands. A map's goal has nobody.
static void newColors(int n);
static void armyColors(bool light, int band);
static void leadBand(int who, int say);
static void band(AWCard card, int film0, int in, int top, int unit) {   // in: the pictures before the 64 that go round. top: a stamp over each (2 blocks)
  int at = 0;
  wiping = top;   // its colors are not those of the top bar
  if (!top) boxColor(true);
  openCard(unit >= 0);
  do {
    drawScene();
    if (scene == AWScene::Map && at < in) viewAgain();
    if (top) stamp(film0 + at * 9, 0, card.y, 16);
    film(film0 + at * (top ? 9 : 7) + top, card.y + top * 8, BandH);
    if (unit >= 0) drawUnitPic(unit + (pictureCount >> 3 & 7), 7, card.y + 13, 0);
    if (++at == in + 64) at = in;
    over = { 0, card.y, WIDTH, card.y + card.h, 0 };
    if (fogSweeping) fogSweep(FogPerBox);   // YOUR TURN on the map: the fog is worked out under the band
  } while (nextPicture(), !(confirmed() || backed()));
  if (top) { sent(); loadColors(palettes + uint8_t(scene) * 32); }
  else boxColor(false);
  wiping = false;
  closeCard(card);
}
static void dialog(AWText text, bool unit = false) {
  const int y = !unit ? 39 : unitY(selected()) + 12 - camY > 80 ? BarH + 2 : HEIGHT - 7 - BandH;
  band({ 1, y, WIDTH - 2, BandH, 0, 0 }, BandFilm + textPlace(text) + army() * 448, 0, 0, unit ? (selSide * KindCount + selected().kind()) * 16 : -1);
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
  gfx_wait();
  newColors(ColorsFace + face[leader()]);
  band({ 1, 30, WIDTH - 2, 66, 0, 0 }, TurnFilm + leader() * 76 * 9, 12, 2, -1);
}

// The wipe: black bars close in from the top and the bottom, about 6 rows each per picture (12 pictures, 0.24 s).
// Out: they meet in the middle. In: they open from black. The bars are only in what goes to the screen (shut, Bar.h): the new screen is drawn once, behind them.
static __attribute__((noinline)) void wipe(bool in) {
  wiping = true;
  if (in) {   // all of the new screen, still behind black
    if (scene == AWScene::Map) { drawAll = mapNew = true; drawMap(); } else battleRows(0, HEIGHT, 3);
  }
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

// Another screen: closes to black, then takes the 16 colors of the new one from the card (tools/standin_colors.py, Sets).
// Every picture goes out in one set of colors, and the last ones in the old set are black: the change is never seen.
static void loadColors(uint32_t at) {
  cardSeek(at);
  cardBytes((uint8_t *)gfx_pal, 32);
  if (scene <= AWScene::Black) armyColors(true, 0);
  else gfx_setPalette(gfx_pal, 16);
}
static void newColors(int n) { memcpy(gfx_pal, cardBlock(NewColors / 512 + n / 16) + n % 16 * 32, 32); gfx_setPalette(gfx_pal, 16); }
static __attribute__((noinline)) void enter(AWScene s) {
  if (s == scene) return;
  if (scene != AWScene::Black) wipe(false);
  scene = s;
  loadColors(palettes + uint8_t(s) * 32);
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
};
struct AWList {          // the menu screen (Title.h)
  uint32_t screen;         // the finished screen behind it all, a place on the card
  uint8_t heading;         // the results: which one
  uint8_t pin;             // Mira slides in: steps left
};
struct AWStory {
  int16_t camX, camY;     // the continent's part on screen: x in 2 pixel steps 0-320, y 0-256
  uint8_t faces[2];       // who stands left and right: cast * 4 + face, 255 nobody
  uint8_t speaker;        // the side whose box shows, 2 a card, 3 the roll, 255 no box
  uint8_t typed, drawn;   // letters of the box shown so far, and those in the picture
  bool full;              // all of them show
  AWText box;             // the box: the speaker's name, then the text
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
static AWText missionText(uint8_t m, uint8_t field) { return TX(storyText) + missionByte(m, field) + (missionByte(m, field + 1) << 8); }

// Who a side is: YOU and ENEMY against the AI, else p1 or p2.
static AWText sideName(uint8_t side, AWText p1, AWText p2) {
  if (match.aiSide == NoAI) return side ? p2 : p1;
  return side == match.aiSide ? TX(LOCA_enemy) : TX(LOCA_you);
}

// A letter of the top bar at printX: its rows into `rows` of `words` words each (Bar.h).
static __attribute__((noinline)) void barLetter(uint32_t *rows, int words, int c) {
  const uint8_t *g = letter(c);
  int x = printX;
  printX += *g++;
  for (int j = 0; j < LetterH; j++, rows += words) {
    rows[x >> 5] |= uint32_t(g[j]) << (x & 31);
    if ((x & 31) > 24) rows[(x >> 5) + 1] |= g[j] >> (32 - (x & 31));
  }
}
static __attribute__((noinline)) void barText(uint32_t *rows, int words, AWText text) {
  seekText(text);
  while (int c = cardByte()) barLetter(rows, words, c);
}
static __attribute__((noinline)) void barNumber(uint32_t *rows, int words, int n) {
  char digits[5], *end = copyNumber(digits, n);
  for (char *p = digits; p < end; p++) barLetter(rows, words, *p);
}
static void barStreak(uint32_t *row, int x, int n) { for (; n; n--, x++) row[x >> 5] |= 1u << (x & 31); }
static void prepareTopBar() {
  gfx_wait();   // the picture on the wire still takes the strips from here
  memset(&bar, 0, sizeof bar);
  bar.side = aiTurn ? match.side : viewer;
  textBold = true;
  const int cash = match.money[viewer] * 100;
  printX = 125;
  for (int v = cash; v || printX == 125; v /= 10) printX -= *letter('0' + v % 10);
  bar.cash = printX - 5;
  barNumber(bar.upper[1], 4, cash);
  printX = 4;
  barText(bar.upper[1], 4, TX(LOCA_day));
  barNumber(bar.upper[1], 4, match.day);
  textBold = false;
  bar.day = printX + 15;
  barStreak(bar.upper[0], bar.day - 29, 15);
  barStreak(bar.upper[10], 3, 16);
  barStreak(bar.upper[10], 108, 17);
  int ready = readyUnits(bar.side);
  printX = 4;
  if (aiTurn) barText(bar.lower[0], 2, TX(LOCA_enemyTurn));
  else if (ready) { barNumber(bar.lower[0], 2, ready); barText(bar.lower[0], 2, TX(LOCA_ready)); }
  if (printX > 4) bar.units = printX + 9;
  bar.charge = leads.who[viewer] ? leads.charge[viewer] : 255;
  static const uint8_t bolt[] = { 12, 6, 15, 12, 6, 2 };
  for (int i = 0; i < 6; i++) bar.right[i + 1][0] = uint32_t(bolt[i]) << 24;
  if (bar.charge != FullCharge) return;
  textBold = true;
  printX = 32;
  barText(bar.right[0], 2, TX(LOCA_charged));
  textBold = false;
}

static __attribute__((noinline)) void heal(AWUnit &u, int hp) {
  hp += u.health;
  u.health = hp > FullHealth ? FullHealth : hp;
}

// At the start of a turn, from Arduwars 1.1: a capture with nobody on the building starts over,
// each own city pays 2000, a unit on an own building of its kind heals 2 (planes at airports, ships at
// shipyards, land units at the others), each own Assist heals the own units next to it by 1.
static __attribute__((noinline)) void earn(int side, int n) { n += match.money[side]; match.money[side] = min(n, 999); }
static void upkeep() {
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
    if (moveClass(kind) < 2 ? bldKind != 3 && bldKind != 4 : bldKind == port) heal(on, 2);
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
static void reinforce() {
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

static void drawCells(int x, int y, uint8_t w, uint8_t h, uint16_t first, uint8_t how);

// Mission 15, SHORT CIRCUIT: every 4th day as player 1's turn starts, Pip hacks Orm on screens of its own (hack in tools/screens.py).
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
static __attribute__((noinline)) void hackScreen(int n, int x) { sent(); screenRows(HackStrip + (n * 64 + tick()) * 16, x, WIDTH); }
// The signal between the bands after t pictures, the line on pixel `line` of 96. lit: the columns of this damage are white, 9 none.
static void drawSignal(int t, int line, int lit) {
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
static __attribute__((noinline)) void shortCircuit() {
  if (match.mission != 15 || match.day & 3) return;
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
static void startTurn() {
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
  leads.signal[side] = 0;   // the own skill of the last turn is over, a new unit may signal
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
  mapChanged = true;
  if (!aiTurn) {   // after the AI's turn the map stays, see startTurn
    match.viewX[match.side] = camX;
    match.viewY[match.side] = camY;
    enter(AWScene::Black);
  }
  match.side ^= 1;
  if (match.side == 0) match.day++;
  if (match.goal[0] == GoalDays && match.day >= match.goal[1]) { winner = 1; return; }   // a story mission: held out
  startTurn();
}

static __attribute__((noinline)) void centerOnUnit(AWUnit &u) { centerOn(u.c, u.r); }
static void refogUnit(AWUnit &u) { refog(u.c, u.r); }
static __attribute__((noinline)) void dropSelection() {
  turn = AWTurn::Free;
  rangeOn = arrowOn = false;
  cursorShown = true;
  prepareCursor();
}

// The units inside the selected carrier come along from (c0, r0) to its tile.
static void moveCargo(uint8_t c0, uint8_t r0) {
  AWUnit &u = selected();
  for (uint8_t k = 0; (k = cargoAt(selSide, c0, r0, k)) != 255; k++) {
    AWUnit &in = unitOf(selSide, k);
    in.c = u.c;
    in.r = u.r;
  }
}

// A camera axis moves a quarter of the way to `to`.
static void follow(int &cam, int to) { cam += (to - cam) >> 2; }

// The selected unit walks along the arrow, 6 pictures per tile, the camera glides after it.
static void walkPath() {
  AWUnit &u = selected();
  walking = true;
  rangeOn = arrowOn = cursorShown = false;
  mapChanged = true;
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
  if (d && hurry()) drawAll = true;   // there at once, with all its units
  else if (uint16_t(d + 3) > 6) to = cam + (d >> 2);   // 4 pixels or more away
  cam = to;
}
static __attribute__((noinline)) bool glideTo(int x, int y) {   // false: it stands there, or at the camera's end
  const int wasX = camX, wasY = camY;
  glideAxis(camX, x);
  glideAxis(camY, y);
  updateMapView();
  return camX != wasX || camY != wasY;
}
static __attribute__((noinline)) void glideCam(int x, int y) { while (glideTo(x, y)) mapPicture(); }

// Unit i of a side leaves the map (it blew up in the battle scene).
// The units inside a carrier go down with it.
static void removeUnit(uint8_t side, uint8_t i) {
  if (!(side | i) && match.goal[0] == GoalEscort) winner = 2;   // the escorted unit (player 1's first) is gone, also inside a carrier
  uint8_t last = --match.unitCount[side];
  unitOf(side, i) = unitOf(side, last);
  moveBit(match.cargo[side], i, last);
  uint8_t &s = leads.signal[side];   // the one that signaled moves along, or is gone
  const int n = s & SignalLost;
  if (n == i + 1) s |= SignalLost;
  else if (n == last + 1) s = (s & SkillUsed) | (i + 1);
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
  const int lost = arena.fighters[h].health - u.health, x = unitX(u), y = unitY(u) - planeLift(u.kind());
  if (!lost || skipping) return;
  playSound(lost < 0 ? SoundBuy : u.health ? SoundHit : SoundDestroyed);
  drawAll = true;   // no unit is missing when it starts
  for (int k = HitPictures; k && !skipping; k--) {
    flash = k & 4 ? &u - match.units[0] + 1 : 0;
    grow(dirty, x - 1, y - 1, x + 25, y + 25);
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
  uint8_t enemy = selSide ^ 1;
  AWUnit &a = selected(), &d = unitOf(enemy, t);
  face(a, d.c, d.r);
  d.facing = a.facing ^ 2;   // the other way
  a.moved = 1;
  if (a.kind() == Ram) d.fortified = 0;   // it breaks the sandbags
  rangeOn = cursorShown = false;
  setFighter(0, selSide, a);
  setFighter(1, enemy, d);
  refreshMap();   // they face each other, with the health before the fight
  uint8_t hit = rollDamage(damage(a, d));
  hurt(d, hit);
  if (d.health && distance(a, d) == 1 && unitReach(a.kind()) == 1 && unitReach(d.kind()) == 1 && (hit = damage(d, a, true)))
    hurt(a, rollDamage(hit));
  if (!battle(a.health, d.health)) {
    mapHit(1, d);
    mapHit(0, a);
  }
  if (!d.health) {
    destroyUnit(enemy, t);
    if (skillOn(selSide) == Pip) {   // SPARE PARTS: 3 health back for a unit destroyed
      arena.fighters[0].health = a.health;
      heal(a, 3);
      mapHit(0, a);
    }
  }
  if (!a.health) destroyUnit(selSide, selUnit);
  refreshMap();
}

// The next target from enemy unit `from` in direction dir (1 or -1), round the list.
static int nextTarget(int from, int dir) {
  int n = enemyCount();
  for (int k = 0; k < n; k++) {
    from = (from + n + dir) % n;
    if (isTarget(from)) return from;
  }
  return from;
}

// Infantry on a building that is not its side's: the building loses the unit's health in capture
// points. At 0 it changes owner, the HQ ends the match. The unit hops on its tile meanwhile.
// A story mission: the selected unit is player 1's and stands on the goal building of a goal of this kind.
static __attribute__((noinline)) bool onGoal(uint8_t kind) {
  AWUnit &u = selected();
  return !selSide && match.goal[0] == kind && !dist(u.c, u.r, match.goal[1], match.goal[2]);
}

static void capture(uint8_t b) {
  static const uint8_t hop[12] = { 0, 2, 4, 5, 6, 6, 5, 4, 2, 0, 0, 0 };
  AWUnit &u = selected();
  u.moved = 1;
  walking = true;
  uint8_t c = u.c, r = u.r;
  walkC = c;
  walkR = r;
  walkX = unitX(u);
  int y0 = unitY(u);
  mapChanged = true;   // the first picture makes the draw list again
  for (int f = aiTurn && (skipping || isFog(c, r)) ? 36 : 0; f < 36;) {   // the AI in the fog: no hop
    mapPicture();
    if (f % 12 == 9) playSound(SoundHop);   // lands
    walkY = y0 - hop[f++ % 12];
    updateMapView();
  }
  walking = false;
  mapChanged = true;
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
  prepareCursor();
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
static __attribute__((noinline)) void unitMenu(bool ambushed) {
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
    prepareCursor();
    int shown = 1 << OLoad;
    if (!boarding) {
      shown = canFortify ? 1 << OFortify : u.fortified ? 1 << OSkip : 1 << OMove;   // a walk clears Fortify
      if (!unloading) {
        if (markTargets()) shown |= 1 << OAttack;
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
      fight(placeTarget);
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
const uint8_t shopFirstOf[4] = { 0, 12, 16, 20 };
const uint8_t shopOrder[KindCount] = { 0, 1, 2, Bulwark, 3, Ram, 4, 5, 6, 7, 8, 9,  Airlift, 10, 11, 12,  17, Lander, 14, 15 };
#define shopOrder tables.shopOrder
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
constexpr uint8_t DialX = 28, DialY = 74, DialTop = 11;   // the chosen unit's middle, the wheel's first row: above it are the top bar's strips
static AWText kindName(uint8_t k) { return TX(LOCA_kinds) + k * 12; }
static void drawDial(int kind, int chosen, int turn) {
  int count = shopCount(kind);
  stamp(DialStamp + army() * 12, 0, DialTop, HEIGHT - DialTop);
  setClip(0, DialTop, WIDTH, HEIGHT);
  for (int d = -2; d <= 2; d++) {   // round and round
    int p = d * 4 + turn, far = p < 0 ? -p : p;
    int y = far * 9, x = DialX - y * y / (150 - y / 2);   // about a circle
    y = p < 0 ? DialY - y : DialY + y;
    int u = shopUnit(kind, (chosen + d + 2 * count) % count);
    if (far) drawUnitPic((match.side * KindCount + u) * 16, x - 12, y - 12, canPay(u) ? 0 : DrawDone);
  }
  noClip();
}
static void drawShopStrips(int kind, int chosen, int ask) {   // a picture per unit: its name, price and values. Without the money or room another one
  const int k = shopUnit(kind, chosen);
  if (!ask) return stamp(ShopStamp + (((k * 2 + army()) * 3 + (match.unitCount[match.side] >= MaxUnits ? 2 : !canPay(k))) * 64 + tick()) * 5, 32, 50, 49);
  AWStrips s = {};
  s.title = BuyStamp + k * 2;
  for (int i = 0; i < 2; i++) s.add(LabelStamp + army() * LabelLook + BuyLabel + i * LabelSize);
  s.chosen = ask - 1;
  s.x = 49;
  s.draw(49);
}
static void shopAgain(int x, int y0, int y1) { redrawPart({ camX + x, camY + y0, camX + WIDTH, camY + y1, 0 }); noClip(); }
static void shop(uint8_t kind) {
  int count = shopCount(kind), step = 255, turn = 0, ask = 0;
  int names = 0;   // so many of the names next to the wheel still need a clean map, one in a picture
  bool dirtyDial = false, asked = false;   // to draw
  int chosen = 0;
  bar.charge = 255;   // its title stands there
  boxColor(true);
  uint16_t &red = gfx_pal[match.side ? 14 : 15];   // the other army's light color, not seen in here: red for "you can not", whatever the characters' colors are
  const uint16_t was = red;
  red = 0xE986;
  gfx_setPalette(gfx_pal, 16);
  drawAll = true;
  openCard(false);
  while (true) {
    drawMap();
    int k = shopUnit(kind, chosen);
    bool pay = canPay(k);
    if (cardHit) {   // all of it, on a clean map
      dirtyDial = true;
      names = 0;
      viewAgain();
      stamp(ShopTitle + (kind - 2) * 2, 32, BarDay + 2, 12);   // under the cash
    }
    if (asked) shopAgain(44, 48, 106);   // only what changed gets a clean map: all of it takes 3 pictures' time
    if (names) { names--; shopAgain(36, names ? 32 : 106, names ? 44 : 118); dirtyDial = true; }
    asked = cardHit = false;   // the map under it hits it
    if (dirtyDial) {
      drawDial(kind, chosen, turn);
      step = 255;
      if (!ask) for (int i = 0; i < 2 - names; i++) stamp(NearStamp + shopUnit(kind, (chosen + (i ? 1 : count - 1)) % count) * 2, 32, i ? 106 : 32, 12);
    }
    drawShopStrips(kind, chosen, ask);
    if (step != (pay && !turn ? pictureCount >> 3 & 7 : 0)) {   // the chosen unit moves
      step = pay && !turn ? pictureCount >> 3 & 7 : 0;
      drawDisc(DialX, DialY, 15, Light);
      if (!turn) drawUnitPic((match.side * KindCount + k) * 16 + step, DialX - 12, DialY - 12, pay ? 0 : DrawDone);
      else { setClip(DialX - 14, DialY - 13, DialX + 15, DialY + 14); drawUnitPic((match.side * KindCount + k) * 16, DialX - 12, DialY - 12 + turn * 9, pay ? 0 : DrawDone); noClip(); }
    }
    dirtyDial = turn;
    if (turn) turn += turn < 0 ? 1 : -1;
    over = { 0, 0, WIDTH, HEIGHT, 0 };
    nextPicture();
    if (backed()) {
      if (!ask) break;
      ask = 0;
      asked = true;
      names = 2;
    }
    else if (pay && confirmed()) {
      if (ask == 1) { addUnit(match.side, k, cursorC, cursorR); playSound(SoundBuy); break; }
      ask = !ask;   // BUY? YES, NO: YES is the default (user, 2026-12-01)
      asked = true;
      names = 2;
    }
    else if (justPressed(UP_BUTTON | DOWN_BUTTON)) {
      if (ask) { ask = 3 - ask; asked = dirtyDial = true; playSound(SoundCursor); }
      else {
        chosen = stepChoice(chosen, count);
        turn = justPressed(DOWN_BUTTON) ? 3 : -3;
        names = 2;
      }
    }
  }
  red = was;
  gfx_setPalette(gfx_pal, 16);
  boxColor(false);
  spot = 0;
  drawAll = true;
  refreshMap();
}

// ---- The save ----

// The match in one block of the card: AWKept as it is.
// A unit's health sits in the 3 free bits of its kind and in the place of `high`, which its tile tells (setHigh).
// AWSAVE.BIN has two blocks, written in turn: when the power goes in the middle of a save, the one before is still there.
// A block: the sum of what follows (4 bytes), which save it is (1 byte, counts up), the match.
constexpr uint8_t SaveVersion = 5;   // another one after every change of what is in it: older saves then do not count
static_assert(sizeof kept <= 504, "the save must fit a block");
static uint8_t saveCount;   // the last save's number
static __attribute__((noinline)) uint32_t saveSum(const uint8_t *b) {
  uint32_t s = SaveVersion;
  for (int i = 4; i < 512; i++) s = s * 33 + b[i];
  return s;
}
static const uint8_t *savedAt(int i) {   // 0: no good save there
  const uint8_t *b = cardBlock(SaveBlock + i);
  return *(const uint32_t *)b == saveSum(b) ? b + 4 : nullptr;
}
static void saveMatch() {
  uint8_t *b = scratch();
  const uint8_t n = saveCount + 1;
  b[4] = n;
  memcpy(b + 8, &kept, sizeof kept);
  *(uint32_t *)b = saveSum(b);
  if (saveWrite(n & 1, b)) saveCount = n;   // else the next save tries the same block again
  else cardRunCount = 0;                    // and the card starts anew
}
static bool loadMatch() {
  const uint8_t *p = savedAt(0);
  const int even = p ? *p : -1;
  p = savedAt(1);
  if (even >= 0 && (!p || int8_t(even - *p) > 0)) p = savedAt(0);
  if (!p) return false;
  saveCount = *p;
  memcpy(&kept, p + 4, sizeof kept);
  return true;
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
  match.aiSide = NoAI;
  if (mission || vsAI) match.aiSide = 1;
  match.mission = mission;
  if (mission) {
    leads = {};
    if (StoryUltimates) {
      leads.who[0] = Heroes[mission - 1];
      if (mission >= FoeSkills) leads.who[1] = Foes[mission - 1];
    }
  }
  loadMap(map);
  match.day = 1;
  if (mission--) for (int i = 0; i < 3; i++) match.goal[i] = missionByte(mission, MisGoal + i);
  if (saved) loadMatch();   // over the start: loadMap set the start owners and views
  playTheme(cardPeek(missionThemes + match.mission) + 1);   // the game theme, or a story mission's battle
  winner = 0;
  turn = AWTurn::Free;
  startTurn();
  if (!saved && !match.mission && match.goal[0]) dialog(match.goalLine);   // a map's own win condition, over the map as the match starts
}

// End Turn box: "N LEFT" (only while units can still act), END TURN, BACK, GIVE UP (asks GIVE UP BATTLE?, in story GIVE UP MISSION?). A works as BACK.
static void endTurnMenu() {
  static const AWText options[] = { TX(LOCA_unitsLeft), 0, TX(LOCA_endTurn), TX(LOCA_back), TX(LOCA_giveUp) };
  uint8_t ready = readyUnits(match.side);
  const int side = match.side;
  int8_t chosen = showBox(0, options, 28 | !!leads.who[side] << 1 | !!ready, ready, leads.who[side] ? SkillLabel + side * LabelSize : 0);   // BACK (3) and A (-1) close it
  if (chosen == 1) useSkill();
  if (chosen == 2) endTurn();
  if (chosen == 4 && showBox(match.mission ? TX(LOCA_giveUpMission) : TX(LOCA_giveUpBattle), noYes, 3) == 1) winner = Quit;
  if (chosen == 0) {   // N LEFT shows only while a unit can still act: the first of them
    AWUnit *o = &unitOf(match.side, 0);
    while (o->moved) o++;
    centerOnUnit(*o);
    updateMapView();
  }
}

// The arrow's tiles from step `from` on are drawn again.
static void arrowRect(uint8_t from, AWRect &to = dirty) {
  if (!arrowOn) return;
  uint8_t c = startC, r = startR;
  for (int i = 0; i <= pathLength; i++) {
    if (i >= from) growTile(to, c, r);
    if (i == pathLength) break;
    c += dirCR[pathDir[i]][0];
    r += dirCR[pathDir[i]][1];
  }
}
// The arrow goes to the cursor's tile now. Only the tiles from the first other step on are drawn again.
static void newPath() {
  uint8_t old[MaxPath], length = pathLength, same = 0;
  bool was = arrowOn;
  memcpy(old, pathDir, MaxPath);
  buildPath(cursorC, cursorR);
  if (was && arrowOn) while (same < length && same < pathLength && old[same] == pathDir[same]) same++;
  none(arrowBox);
  arrowRect(0, arrowBox);
  arrowRect(same);
  arrowShown = arrowOn;   // its tiles are all in the dirty rectangle
  if (!was) return;
  for (int i = 0; i < MaxPath; i++) { uint8_t d = pathDir[i]; pathDir[i] = old[i]; old[i] = d; }   // the old one's tiles too
  uint8_t now = pathLength;
  bool on = arrowOn;
  pathLength = length;
  arrowOn = true;
  arrowRect(same);
  arrowOn = on;
  pathLength = now;
  memcpy(pathDir, old, MaxPath);
}

// Once per picture on the map.
static __attribute__((noinline)) void updateTurn() {
  uint8_t lastC = cursorC, lastR = cursorR;
  panCamera();
  updateMapView();
  if (turn == AWTurn::Selected && (cursorC != lastC || cursorR != lastR)) {
    newPath();
    prepareCursor();   // the cursor stays on the arrow's end (user, 2026-11-30)
  }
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
