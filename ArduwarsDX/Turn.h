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
static void nextPicture() {
  musicWork();
  glints(true);
  sendPicture();
  pictureCount++;
}

// A picture of the map: between two steps of thinking, a walk or a glide.
static __attribute__((noinline)) void mapPicture() {
  drawMap();
  nextPicture();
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
  if (justPressed(DOWN_BUTTON)) chosen++;
  if (justPressed(UP_BUTTON)) chosen += count - 1;
  return chosen % count;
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
  if (drawAll) { mapPicture(); cardHit = true; return; }   // all of it dark in a picture of its own, the card comes in the next one
  darken(MapTop, HEIGHT);
  if (!unit) return;
  AWUnit &u = selected();
  int x = unitX(u), y = unitY(u);
  redrawPart({ x, y - PlaneLift, x + 24, y + 24, 0 });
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

// A card with a title and a list to pick from. The options are the texts of `list` (a list in flash) whose bit is set in `shown`, bit 0 for
// the first. `number` goes in front of the first one. B picks: returns the text's place in the list. A: -1, the same as the leaving line
// (BACK, RETURN, NO), only the orders without RETURN stay.
constexpr uint8_t CardRow = 13, CardHead = 21;   // a line, and what the title and the edges take
enum : uint8_t { OLoad, OAttack, OCapture, OUnload, OFortify, OSkip, OMove, OReturn };   // the orders and their places
extern const AWText orders[];
static int8_t pickCard(const AWCard &card, AWText title, const AWText *list, uint8_t shown, uint8_t number) {
  int8_t chosen = 0;
  int pick = 0, count = 0;
  for (int bits = shown; bits; bits >>= 1) count += bits & 1;
  while (true) {
    drawScene();
    if (cardHit || scene >= AWScene::Menu) {
      cardHit = false;
      drawCardOf(card);
      printTitle(card.x + 8, card.y + 5, title);
      fillRect(card.x + 6, card.y + 16, card.w - 12, 1, Line);
      int y = card.y + 19, line = chosen;
      for (int i = 0, bits = shown; bits; i++, bits >>= 1, y += CardRow) {
        if (!(bits & 1)) { y -= CardRow; continue; }
        textWhite = !line--;
        if (textWhite) { pick = i; cardRect(card.x + 3, y, card.w - 6, CardRow, 0x113, Green); }
        int x = card.x + 7;
        if (number && !i) { printCharAt(x + 1, y + 3, '^'); printNumber(x + 13, y + 3, number); x = printX; }
        printAt(x, y + 3, list[i]);
      }
      textWhite = false;
    }
    if (scene == AWScene::Map) growCard(card, over, 0, 0);   // it is still there: the map leaves it alone
    nextPicture();
    if (confirmed()) break;
    if ((list != orders || shown >> OReturn) && backed()) { pick = -1; break; }
    chosen = stepChoice(chosen, count);
    if (justPressed(UP_BUTTON | DOWN_BUTTON)) cardHit = true;
  }
  closeCard(card);
  return pick;
}
// A question or a list in the middle of the screen.
static int8_t showBox(AWText title, const AWText *list, uint8_t shown, uint8_t number = 0) {
  int w = max(80, titleWidth(title) + 16), h = CardHead;
  for (int i = 0, bits = shown; bits; i++, bits >>= 1) if (bits & 1) { h += CardRow; w = max(w, int(textWidth(list[i], 14))); }
  openCard(false);
  return pickCard({ (WIDTH - w) / 2, 67 - h / 2, w, h, 0, 0 }, title, list, shown, number);
}
// The answers of every question, and the orders (unitMenu).
const AWText noYes[] = { TX(LOCA_no), TX(LOCA_yes), TX(LOCA_no) };   // noYes + 1: YES, NO (the buy box)
extern const AWText orders[] = { TX(LOCA_load), TX(LOCA_attack), TX(LOCA_capture), TX(LOCA_unload), TX(LOCA_fortify), TX(LOCA_skipTurn), TX(LOCA_moveOrder), TX(LOCA_return) };

// One line on a card, B or A closes it. unit: it points at the selected unit. On the black screen between two turns the side's soldier stands over it.
static void dialog(AWText text, bool unit = false) {
  int w = titleWidth(text) + 16;
  AWCard card = { (WIDTH - w) / 2, 58, w, 17, 0, 0 };
  bool black = scene == AWScene::Black;
  if (black) { card.y = 78; card.tip = 64; card.point = 77; }
  if (unit) {
    AWUnit &u = selected();
    int top = unitY(u) - camY, y = top - planeLift(u.kind()) - 24;
    bool above = y > MapTop;
    if (!above) y = top + 31;
    card.tip = min(max(unitX(u) + 12 - camX, 12), WIDTH - 13);
    card.x = min(max(card.tip - w / 2, 2), WIDTH - 2 - w);
    card.y = min(max(y, MapTop + 2), HEIGHT - 20);
    card.point = above ? card.y + 17 : card.y - 1;
  }
  openCard(unit);
  do {
    drawScene();
    if (cardHit || black) {
      cardHit = false;
      if (black) {
        drawDisc(64, 52, 18, Green);
        drawDisc(64, 52, 15, Moss);
        drawPiece(match.side * KindCount * 16 + (pictureCount >> 3 & 7), 52, 40, 0);
      }
      drawCardOf(card);
      printTitle(card.x + 8, card.y + 5, text);
    }
    growCard(card, over, 0, 0);
    if (fogSweeping) fogSweep(FogPerBox);   // YOUR TURN on the map: the fog is worked out under the box
  } while (nextPicture(), !(confirmed() || backed()));
  closeCard(card);
}

// The wipe: black bars close in from the top and the bottom, about 6 rows each per picture (12 pictures, 0.24 s).
// Out: they meet in the middle. In: they open from black.
static void wipe(bool in) {
  bool map = scene == AWScene::Map;
  for (int step = 0; step < 12; step++) {
    int shift = in ? 66 - 6 * step : 6 * (step + 1);   // rows covered on each side
    sent();
    if (map) {   // closing: the bars alone. Opening: only the rows that come free
      if (in && shift < HEIGHT / 2) { openMap(shift); nextPicture(); continue; }
    }
    else if (in && shift < HEIGHT / 2 && scene == AWScene::Battle) {   // the battle scene opens: only the rows that come free
      battleRows(shift, shift + 6, 3);
      battleRows(HEIGHT - 6 - shift, HEIGHT - shift, 3);
      nextPicture();
      continue;
    }
    if (shift > HEIGHT / 2) shift = HEIGHT / 2;
    fillRect(0, 0, WIDTH, shift, Black);
    fillRect(0, HEIGHT - shift, WIDTH, shift, Black);
    nextPicture();
  }
  if (map && in) { openMap(0); over = { 0, HEIGHT, 0, HEIGHT }; }
}

// Another screen: closes to black, then takes the 16 colors of the new one from the card (tools/standin_colors.py, Sets).
// Every picture goes out in one set of colors, and the last ones in the old set are black: the change is never seen.
static __attribute__((noinline)) void enter(AWScene s) {
  if (s == scene) return;
  if (scene != AWScene::Black) wipe(false);
  scene = s;
  cardSeek(palettes + uint8_t(s) * 32);
  cardBytes((uint8_t *)gfx_pal, 32);
  gfx_setPalette(gfx_pal, 16);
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

// The top bar over the map: player, day, a pawn and the units that can still act (none: no pawn), CASH
// right-aligned. Its letters are found when the map changes (prepareTopBar, from updateMapView): the left part, zeros, the right part.
constexpr uint8_t BarLetters = 26;
// The battle scene (Battle.h) keeps its state in the same bytes: the map's top bar is not drawn while it shows,
// and fight() remakes the bar after it (refreshMap).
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
  char barText[BarLetters];
  AWBattle arena;
  AWStory story;
  AWList list;
};
static_assert(sizeof(AWStory) <= BarLetters, "the story state too");
static_assert(sizeof(AWBattle) <= BarLetters, "the battle state must fit into the top bar's bytes");

static __attribute__((noinline)) uint8_t missionByte(int m, int field) { return cardPeek(storyMissions + 2 + m * MissionSize + field); }
static AWText missionText(uint8_t m, uint8_t field) { return TX(storyText) + missionByte(m, field) + (missionByte(m, field + 1) << 8); }

static char *copyText(char *p, AWText text) {
  seekText(text);
  char c;
  while ((c = cardByte()) != 0) *p++ = c;
  return p;
}

// Who a side is: YOU and ENEMY against the AI, else p1 or p2.
static __attribute__((noinline)) AWText sideName(uint8_t side, AWText p1, AWText p2) {
  if (match.aiSide == NoAI) return side ? p2 : p1;
  return side == match.aiSide ? TX(LOCA_enemy) : TX(LOCA_you);
}

static void prepareTopBar() {
  uint8_t side = viewer;
  memset(barText, 0, BarLetters);
  char *p = copyText(barText, sideName(side, TX(LOCA_p1), TX(LOCA_p2)));   // YOU against the AI
  *p++ = ' ';
  p = copyNumber(copyText(p, TX(LOCA_day)), match.day);
  *p++ = ' ';
  uint8_t ready = readyUnits(side);   // units that can still act: a pawn and how many (user, 2026-12-01)
  if (ready) { *p++ = '^'; copyNumber(p, ready); }
  char money[11];   // CASH 99900
  uint16_t cash = match.money[side];
  p = copyNumber(copyText(money, TX(LOCA_money)), cash);
  if (cash) p = copyText(p, TX(LOCA_hundreds));
  memcpy(barText + BarLetters - (p - money), money, p - money);
}

// Rows 0-9 white, row 10 black. The letters sit on row 1.
static void drawTopBar() {
  fillRect(0, 0, WIDTH, MapTop - 1, White);
  fillRect(0, MapTop - 1, WIDTH, 1, Black);
  printY = 1;
  printX = 2;
  int i = BarLetters, right = WIDTH - 1;
  for (const char *p = barText; *p; p++) printChar(*p);
  while (barText[i - 1]) right -= *letter(barText[--i]);
  printX = right;
  while (i < BarLetters) printChar(barText[i++]);
}

static __attribute__((noinline)) void heal(AWUnit &u, int hp) {
  hp += u.health;
  u.health = hp > FullHealth ? FullHealth : hp;
}

// At the start of a turn, from Arduwars 1.1: a capture with nobody on the building starts over,
// each own city pays 2000, a unit on an own building of its kind heals 2 (planes at airports, ships at
// shipyards, land units at the others), each own Assist heals the own units next to it by 1.
static __attribute__((noinline)) void upkeep() {
  int side = match.side, me = side + 1;
  for (int i = 0; i < buildingCount; i++) {
    readBuilding(i);
    AWBuilding &b = match.buildings[i];
    if (!unitOn(bldC, bldR)) b.capture = fullCapture(bldKind);
    if (b.owner != me) continue;
    if (bldKind == 1) { uint16_t &m = match.money[side]; m += 20; if (m > 999) m = 999; }
    uint8_t u = unitAt(side, bldC, bldR);
    if (u == 255) continue;
    AWUnit &on = unitOf(side, u);
    uint8_t kind = on.kind();
    uint8_t port = kind < FirstShip ? 3 : 4;   // planes heal at airports, ships at shipyards
    if (kind < FirstPlane || kind == Bulwark ? bldKind != 3 && bldKind != 4 : bldKind == port) heal(on, 2);
  }
  for (int a = 0; a < match.unitCount[side]; a++) {
    AWUnit &as = unitOf(side, a);
    if (as.kind() != Assist) continue;
    AWUnit *o = &unitOf(side, 0);
    for (int i = match.unitCount[side]; i; i--, o++)
      if (distance(as, *o) == 1) heal(*o, 1);
  }
}

// The map's reinforcements whose day has come arrive as the day starts (after the map's tiles, tools/mapconv.py:
// a count, then per unit its day, its side and the AWUnit). A taken tile or a full army: that one stays away.
// Side 2: that day the player 2 unit holding this tile stops holding (a dead one's tile is empty or free to move).
static void reinforce() {
  cardSeek(mapGrid + mapW * mapH);
  for (int n = cardByte(); n; n--) {
    int day = cardByte(), s = cardByte();
    AWUnit u;
    cardUnit(u);
    if (day != match.day) continue;
    if (s > 1) {
      uint8_t i = unitAt(1, u.c, u.r);
      if (i != 255) unitOf(1, i).seen = 0;
    } else if (match.unitCount[s] < MaxUnits && !unitOn(u.c, u.r)) unitOf(s, match.unitCount[s]++) = u;
  }
}

static void drawCells(int x, int y, uint8_t w, uint8_t h, uint16_t first, uint8_t how);
// PRESS B, blinking, white on a black strip: one picture made of LOCA_pressB, its letters would be 5 reads.
static __attribute__((noinline)) void pressB(uint8_t y) { if (pictureCount & 32) drawCells(44, y - 1, 40, 9, PressPieces, 0); }

// Mission 15, SHORT CIRCUIT: every 4th day as player 1's turn starts, Pip hacks Orm on screens of its own (hack in tools/screens.py).
// A line runs over the signal, 32 columns, there and back. B stops it: on the middle 2 columns of the peak every Orm unit loses
// 3 health, on its other 6 one, none dies. Beside it or after 5 seconds: nothing. The peak stands in another place each time.
enum : uint8_t { HackAsk, HackRun, HackMiss, HackHit, HackCalm, HackPower };
constexpr int HackTime = 5 * PicturesPerSecond;
uint8_t hackPeak;   // the column left of the peak, 0-22
static int hackDamage(int column) {
  unsigned n = column - 1 - hackPeak;
  return n > 7 ? 0 : n == 3 || n == 4 ? 3 : 1;
}
// The signal after t pictures with the line on pixel `line` of 96. lit: the columns of this damage are white, 9 none.
static void drawSignal(int t, int line, int lit) {
  cardRect(8, 95, 112, 27, 1, Black);
  uint8_t noise = t >> 3;
  for (int i = 0; i < 32; i++) {
    noise = noise * 5 + 1 + i;
    int d = hackDamage(i), n = d ? 0x34577543 >> (i - 1 - hackPeak) * 4 & 15 : 1 + (noise >> 4) % 3;   // blocks high
    int color = d == lit ? White : d > 1 ? 14 : d ? Line : 5;
    for (int y = 118; n; n--, y -= 3) fillRect(16 + i * 3, y, 2, 2, color);
  }
  fillRect(15 + line, 96, 3, 25, White);
  for (int i = 0; i < 10; i++) {   // the time left, half a second a block, the last 3 in red
    int left = HackTime - t;
    fillRect(75 + i * 4, 86, 3, 5, i * (HackTime / 10) >= left ? Moss : left > HackTime * 3 / 10 ? Pine : 6);
  }
}
static void hackScreen(int n, int x) { sent(); screenRows(HackStrip + n * 16, x, WIDTH); }
static __attribute__((noinline)) void shortCircuit() {
  if (match.mission != 15 || match.day & 3) return;
  enter(AWScene::Story);
  hackScreen(HackAsk, 0);
  do { sent(); nextPicture(); } while (!confirmed());
  hackPeak = (hackPeak + 4 + (pictureCount & 15)) % 23;   // 4 columns or more from the last one
  hackScreen(HackRun, 0);
  int t = 0, line, damage = 0;
  for (; t < HackTime; t++) {
    line = t * 9 / 5 % 192;
    if (line > 95) line = 191 - line;
    sent();
    drawSignal(t, line, 9);
    nextPicture();
    if (!confirmed()) continue;
    damage = hackDamage(line / 3);
    for (int k = 0; k < 33; k++) { sent(); drawSignal(t, line, k & 8 ? 9 : damage); nextPicture(); }   // the line stands, what it hit blinks
    break;
  }
  for (int i = 0; i < match.unitCount[1]; i++) { AWUnit &u = unitOf(1, i); if (u.health > damage) u.health -= damage; }
  playSound(damage > 1 ? SoundDestroyed : damage ? SoundHit : SoundBack);
  int moving = damage > 1 ? 40 : damage * 13;   // pictures: the screen shakes, Orm flickers under power
  for (int k = 0; k < 25 || !confirmed(); k++) {
    sent();   // every time: the next picture gets its glints
    if (damage > 1 && k < 3) fillRect(0, 0, WIDTH, HEIGHT, White);
    else if (k <= moving) hackScreen(damage > 1 ? k / 10 & 1 ? HackCalm : HackPower : HackMiss + damage, k < moving && k & 1 ? damage + 1 : 0);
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
  viewer = shown;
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
  dialog(hotSeat ? (side ? TX(LOCA_player2) : TX(LOCA_player1)) : aiTurn ? TX(LOCA_enemyTurn) : TX(LOCA_yourTurn));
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
static void dropSelection() {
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
  u.fortified = 0;   // walking leaves the sandbags behind
  setHigh(u);
  if (!unloading) moveCargo(startC, startR);   // out of a carrier: the other unit inside stays
  centerOnUnit(u);
  refreshMap();
}

// ---- Fights ----

#include "Battle.h"

// The camera glides a quarter of the way to tile (c, r) each picture.
static __attribute__((noinline)) void glideAxis(int &cam, int to) {
  int d = to - cam;
  if (uint16_t(d + 3) > 6) to = cam + (d >> 2);   // 4 pixels or more away
  cam = to;
}
static void glideTo(uint8_t c, uint8_t r) {
  glideAxis(camX, centerX(c, r));
  glideAxis(camY, centerY(c, r));
  updateMapView();
}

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
static void fight(uint8_t t) {
  uint8_t enemy = selSide ^ 1;
  AWUnit &a = selected(), &d = unitOf(enemy, t);
  face(a, d.c, d.r);
  d.facing = a.facing ^ 2;   // the other way
  a.moved = 1;
  rangeOn = cursorShown = false;
  setFighter(0, selSide, a);
  setFighter(1, enemy, d);
  uint8_t hit = rollDamage(damage(a, d));
  hurt(d, hit);
  if (d.health && distance(a, d) == 1 && unitReach(a.kind()) == 1 && unitReach(d.kind()) == 1 && (hit = damage(d, a)))
    hurt(a, rollDamage(hit));
  battle(a.health, d.health);
  if (!d.health) destroyUnit(enemy, t);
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

// The targets show like the move range, the camera glides to the chosen one. The D-pad steps through
// them (right and down forward, left and up back), B attacks, A goes back to the menu (returns false).
static bool chooseTarget() {
  uint8_t t = nextTarget(enemyCount() - 1, 1);
  rangeOn = cursorShown = true;
  prepareCursor();
  while (true) {
    mapPicture();
    AWUnit &e = enemy(t);
    glideTo(e.c, e.r);
    if (confirmed()) { fight(t); return true; }
    if (backed()) {
      centerOnUnit(selected());
      updateMapView();
      return false;
    }
    if (justPressed(RIGHT_BUTTON | DOWN_BUTTON)) t = nextTarget(t, 1);
    if (justPressed(LEFT_BUTTON | UP_BUTTON)) t = nextTarget(t, -1);
  }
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
  for (int f = aiTurn && isFog(c, r) ? 36 : 0; f < 36;) {   // the AI in the fog: no hop
    mapPicture();
    if (f % 12 == 9) playSound(SoundThump);   // lands
    walkY = y0 - hop[f++ % 12];
    updateMapView();
  }
  walking = false;
  mapChanged = true;
  AWBuilding &bd = match.buildings[b];
  if (u.health < bd.capture) { bd.capture -= u.health; return; }
  readBuilding(b);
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

static void glideY(int to) {
  while (camY != to) {
    mapPicture();
    glideAxis(camY, to);
    updateMapView();
  }
}
// The selected unit's orders on a white card that points at it, the map dark around it. The card hangs under the unit, near
// the lower end of the map it stands over it. The camera makes room first and goes back after. Returns the chosen order, A is RETURN where there is one.
constexpr uint8_t CardX = 20, CardW = 88;
static uint8_t orderCard(uint8_t shown) {
  AWUnit &u = selected();
  int h = CardHead;
  for (int bits = shown; bits; bits >>= 1) if (bits & 1) h += CardRow;
  const int back = camY, unitTop = unitY(u);
  int to = max(back, unitTop + 32 + h - HEIGHT);
  bool above = to > (mapW + mapH) * 12 + 48 - HEIGHT;   // as far as the camera goes
  if (above) to = min(back, unitTop - planeLift(u.kind()) - h - 16);
  glideY(to);
  const int y = unitTop - camY + (above ? -planeLift(u.kind()) - h - 7 : 31), tip = unitX(u) + 12 - camX, point = above ? y + h : y - 1;
  openCard(true);
  int8_t pick = pickCard({ CardX, y, CardW, h, tip, point }, TX(LOCA_kinds) + u.kind() * 12, orders, shown, 0);
  if (pick < 0) pick = OReturn;
  if (pick != OAttack) glideY(back);   // ATTACK: the camera goes to the target
  return pick;
}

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
  bool canFortify = !boarding && !unloading && !dist(u.c, u.r, startC, startR) && (u.kind() < FirstPlane || u.kind() == Bulwark) && !u.fortified;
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
    uint8_t shown = 1 << OLoad;
    if (!boarding) {
      shown = canFortify ? 1 << OFortify : u.fortified ? 1 << OSkip : 1 << OMove;   // a walk clears Fortify
      if (!unloading) {
        if (markTargets()) shown |= 1 << OAttack;
        if (canCapture) shown |= 1 << OCapture;
        if (loadOf(selSide, u.c, u.r)) shown |= 1 << OUnload;
      }
    }
    if (canCancel) shown |= 1 << OReturn;   // takes the move back
    int o = boarding && unloading ? OLoad : orderCard(shown);   // back inside: no box
    if (o == OAttack) {
      if (chooseTarget()) break;
      continue;
    }
    if (o == OCapture) {
      capture(b);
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
const uint8_t shopFirstOf[4] = { 0, 11, 15, 19 };
const uint8_t shopOrder[KindCount] = { 0, 1, Bulwark, 2, 3, 4, 5, 6, 7, 8, 9,  Airlift, 10, 11, 12,  17, Lander, 14, 15 };
static uint8_t shopFirst(uint8_t kind) { return shopFirstOf[kind - 2]; }
static uint8_t shopCount(uint8_t kind) { return shopFirstOf[kind - 1] - shopFirst(kind); }
static uint8_t shopUnit(uint8_t kind, uint8_t i) { return shopOrder[shopFirst(kind) + i]; }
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
constexpr uint8_t DialX = 28, DialY = 70, ShopX = 52, ShopY = 37;   // the chosen unit's middle, the card
constexpr uint8_t Warn = 6;   // "you can not": army 1's dark red. ponytail: a stand-in color, 7 in the color art's set (sources/color-art/colorart.py)
static AWText kindName(uint8_t k) { return TX(LOCA_kinds) + k * 12; }
// turn: quarters of a step the dial still has to go.
static void drawDial(int kind, int chosen, int turn) {
  int count = shopCount(kind);
  setClip(0, MapTop, ShopX - 6, HEIGHT);   // up to the card's pointer: the card stays while the dial turns
  drawDisc(-46, DialY, 91, Black);
  drawDisc(-46, DialY, 90, Pine);
  drawDisc(-46, DialY, 56, Black);
  drawDisc(-46, DialY, 55, Moss);
  for (int units = 0; units < 2; units++) {   // the discs, then the units over them
    for (int d = -3; d <= 3; d++) {   // round and round
      int p = d * 4 + turn, far = p < 0 ? -p : p;
      int y = far <= 4 ? far * 33 / 4 : far * 7 + 5, x = DialX - y * y / (150 - y / 2);   // about a circle
      if (y > 74) continue;
      y = p < 0 ? DialY - y : DialY + y;
      if (units) {
        int u = shopUnit(kind, (chosen + d + 3 * count) % count);
        drawPiece((match.side * KindCount + u) * 16, x - 12, y - 12, canPay(u) ? 0 : DrawDone);
      }
      else {
        drawDisc(x, y, 14, Black);
        drawDisc(x, y, 13, Pine);
      }
    }
    if (units) break;
    drawDisc(DialX, DialY, 18, Black);
    drawDisc(DialX, DialY, 17, canPay(shopUnit(kind, chosen)) ? Green : Light);
    drawDisc(DialX, DialY, 15, Moss);
  }
  noClip();
}
// ask: 0 the unit's card, 1 the question BUY? with YES chosen, 2 with NO.
static void drawShopCard(int k, int ask) {
  static const AWText stats[3] = { TX(LOCA_move), TX(LOCA_attackStat), TX(LOCA_armor) };
  drawCard(ShopX, ShopY, 72, 66, 51, DialY);
  bool pay = canPay(k), full = match.unitCount[match.side] >= MaxUnits;
  int y = ShopY + 20;
  if (ask) {
    printTitle(ShopX + 7, ShopY + 5, kindName(k));
    fillRect(ShopX + 6, ShopY + 16, 60, 1, Line);
    printAt(ShopX + 7, ++y, TX(LOCA_buyAsk));
    for (int i = 0; i < 2; i++) {
      textWhite = ask == i + 1;
      if (textWhite) cardRect(ShopX + 3, ShopY + 34 + i * 14, 66, CardRow, 0x113, Green);
      printAt(ShopX + 7, ShopY + 37 + i * 14, noYes[i + 1]);
    }
    textWhite = false;
  }
  else {
    cardRect(ShopX + 3, ShopY + 3, 66, CardRow, 0x113, pay ? Green : Light);
    textWhite = textBold = true;
    printAt(ShopX + 7, ShopY + 6, kindName(k));
    textWhite = textBold = false;
    fillRect(ShopX + 6, ShopY + 31, 60, 1, Line);
    for (int i = 0; i < 3; i++) {
      int row = ShopY + 35 + i * 10;
      printGray = Green;
      printCharAt(ShopX + 7, row, "*#$"[i]);
      printGray = Black;
      printAt(ShopX + 18, row, stats[i]);
      printRight(119, row, i ? unitStat(k, i == 1 ? 0 : 2) : unitMove[k]);
    }
    if (full) printGray = Warn;
    printAt(ShopX + 7, y, full ? TX(LOCA_armyFull) : TX(LOCA_price));
  }
  if (!pay) printGray = Warn;
  if (!full) printRight(119, y, unitPrice[k] * 100);
  printGray = Black;
}
static void shop(uint8_t kind) {
  static const AWText titles[3] = { TX(LOCA_workshop), TX(LOCA_airport), TX(LOCA_shipyard) };
  int count = shopCount(kind), step = 255, turn = 0, ask = 0;
  bool dial = false, card = false;   // to draw
  int8_t chosen = 0;
  drawAll = true;
  openCard(false);
  while (true) {
    drawMap();
    int k = shopUnit(kind, chosen);
    bool pay = canPay(k);
    if (cardHit) {   // the map was drawn under it
      dial = card = true;
      AWText title = titles[kind - 2];
      int w = titleWidth(title) + 14;
      drawCard(124 - w, 14, w, 13);
      printTitle(131 - w, 17, title);
    }
    if (dial) { drawDial(kind, chosen, turn); step = 255; }
    if (card) drawShopCard(k, ask);
    if (pay && !turn && step != (pictureCount >> 3 & 7)) {   // the chosen unit moves
      step = pictureCount >> 3 & 7;
      drawDisc(DialX, DialY, 15, Moss);
      drawPiece((match.side * KindCount + k) * 16 + step, DialX - 12, DialY - 12, 0);
    }
    dial = turn;
    card = cardHit = false;
    if (turn) turn += turn < 0 ? 1 : -1;
    over = { 0, MapTop, WIDTH, HEIGHT, 0 };
    nextPicture();
    if (backed()) {
      if (!ask) break;
      ask = 0;
      card = true;
    }
    else if (pay && confirmed()) {
      if (ask == 1) { addUnit(match.side, k, cursorC, cursorR); break; }
      ask = !ask;   // BUY? YES, NO: YES is the default (user, 2026-12-01)
      card = true;
    }
    else if (justPressed(UP_BUTTON | DOWN_BUTTON)) {
      if (ask) ask = 3 - ask;
      else {
        chosen = stepChoice(chosen, count);
        turn = justPressed(DOWN_BUTTON) ? 3 : -3;
        dial = true;
      }
      card = true;
    }
  }
  spot = 0;
  drawAll = true;
  refreshMap();
}

// ---- The save ----

// The match in one flash page (at most 244 bytes): all of AWMatch, but the units packed in 3 bytes each (unpack in Match.h).
// A unit's health sits in the 3 free bits of its kind and in the place of `high`, which its tile tells (setHigh).
constexpr uint32_t SaveMagic = save::magic("AWDX");
constexpr uint8_t SaveVersion = 2;
constexpr uint16_t SaveHead = offsetof(AWMatch, units), SaveTail = sizeof(AWMatch) - offsetof(AWMatch, cargo);
constexpr uint16_t SaveSize = SaveHead + SaveTail + 2 * MaxUnits * 3 + 2;   // the won missions last
static_assert(SaveSize <= save::MAX_DATA, "the match must fit a save page");
static void saveMatch() {
  if (!save::available()) return;
  scratch();   // the save's buffer may be the same bytes
  uint8_t *p = (uint8_t *)save::buffer();
  memcpy(p, &match, SaveHead);
  memcpy(p + SaveHead, match.cargo, SaveTail);
  p += SaveHead + SaveTail;
  const AWUnit *u = match.units[0];
  for (int i = 2 * MaxUnits; i; i--, u++) {
    *p++ = u->c | u->moved << 5 | u->fortified << 6 | u->seen << 7;
    *p++ = u->r | (u->health & 8) << 2 | u->facing << 6;
    *p++ = u->type | u->health << 5;
  }
  *p++ = storyWon;
  *p = storyWon >> 8;
  save::write(SaveMagic, SaveVersion, SaveSize);
}
static bool loadMatch() {
  scratch();
  const uint8_t *p = (const uint8_t *)save::read(SaveMagic, SaveVersion, SaveSize);
  if (!p) return false;
  memcpy(&match, p, SaveHead);
  memcpy(match.cargo, p + SaveHead, SaveTail);
  p += SaveHead + SaveTail;
  AWUnit *u = match.units[0];
  for (int i = 2 * MaxUnits; i; i--, p += 3) unpack(*u++, p[0], p[1], p[2] & 31, p[2] >> 5 | (p[1] & 0x20) >> 2);
  storyWon = p[0] | p[1] << 8;
  return true;
}

// A new match: money, start units and building owners from the map (loadMap). map: the map, + VsAI against the computer,
// StoryMission + a mission (against the computer, with its goal), or Continue (the saved match is in `match`).
static void startMatch(uint8_t map) {
  bool saved = map == Continue, vsAI = !saved && map & VsAI;
  int mission = 0;
  if (saved) map = match.map;
  else if (vsAI) map &= ~VsAI;
  else if (map >= StoryMission) { mission = map - StoryMission + 1; map = missionByte(mission - 1, MisMap); }
  memset(&match, 0, sizeof(match));
  match.aiSide = NoAI;
  if (mission || vsAI) match.aiSide = 1;
  match.mission = mission;
  loadMap(map);
  match.day = 1;
  if (mission--) for (int i = 0; i < 3; i++) match.goal[i] = missionByte(mission, MisGoal + i);
  if (saved) {   // over the start: loadMap set the start owners and views
    loadMatch();
    for (uint8_t side = 0; side < 2; side++)
      for (int i = 0; i < match.unitCount[side]; i++) setHigh(unitOf(side, i));
  }
  playTheme(cardPeek(missionThemes + match.mission) + 1);   // the game theme, or a story mission's battle
  winner = 0;
  turn = AWTurn::Free;
  startTurn();
  if (!saved && !match.mission && match.goal[0]) dialog(match.goalLine);   // a map's own win condition, over the map as the match starts
}

// End Turn box: "N LEFT" (only while units can still act), END TURN, BACK, GIVE UP (asks GIVE UP BATTLE?, in story GIVE UP MISSION?). A works as BACK.
static void endTurnMenu() {
  static const AWText options[] = { TX(LOCA_unitsLeft), TX(LOCA_endTurn), TX(LOCA_back), TX(LOCA_giveUp) };
  uint8_t ready = readyUnits(match.side);
  int8_t chosen = showBox(TX(LOCA_command), options, ready ? 15 : 14, ready);   // BACK (2) and A (-1) close it
  if (chosen == 1) endTurn();
  if (chosen == 3 && showBox(match.mission ? TX(LOCA_giveUpMission) : TX(LOCA_giveUpBattle), noYes, 3) == 1) winner = Quit;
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
