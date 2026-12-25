#pragma once
// The battle scene: the FX scene (see Battle.h there) on 128 rows, stand-in pictures and layout. The attacker stands in the left half, the defender in
// the right half, each on the background of its own tile, mirrored on the right. On top of each half a metal card in the army's color: name, health as bar and number, a shield with the points of cover.
// One figure per 3 or so health points. The attacker fires, the shot flies across, the defender's health counts down and its figures
// blow up one by one. Then the counterattack, then back. The rules are decided in fight() (Turn.h) before the scene plays.
// Only the rows that change are drawn again. The backgrounds come straight from the card (8 blocks a half), the figures through the cache.
constexpr uint8_t ShotFrame = 2, SparkFrame = 3, NoFx = 255;
const int8_t figureXY[3][2] = { { 15, 40 }, { -4, 56 }, { 14, 73 } };   // in the left half, back to front, on the ground. n figures use the last n. Planes fly AirUp rows higher
constexpr uint8_t FightTop = 26, FightBottom = 122, PlateH = 25, ShotY = 62, AirUp = 16, PressY = 119, NameBottom = 13;   // the rows of the figures, the plate with its shields, the shot, PRESS B

static __attribute__((noinline)) uint8_t figures(uint8_t health) { return uint8_t(health * 3 + 9) / 10; }   // 10-7: 3, 6-4: 2, 3-1: 1

static void setFighter(uint8_t h, uint8_t side, const AWUnit &u) {
  AWFighter &f = arena.fighters[h];
  f.side = side;
  f.kind = u.kind();
  f.health = u.health;
  f.dx = 0;
  uint8_t b = buildingAt(u.c, u.r);
  unsigned sort = f.kind - FirstPlane;   // 0-3 a plane, 4-7 a ship
  bool plane = sort < 4;
  f.back = plane ? 13 : sort < 8 ? 3 : b == 255 ? terrainAt(u.c, u.r) : bldKind == 0 && ownerOf(b) == 2 ? 12 : 7 + (bldKind == Lab ? 1 : bldKind);   // ships always at sea, a lab fights on the city's
  f.shields = plane ? 0 : coverAt(u.c, u.r) + (u.fortified ? FortifyBonus : 0);
}

// A picture in half h, x from the outer edge: the right half is the left one mirrored.
static __attribute__((noinline)) void inHalf(int h, int x, int y, int w, int high, int piece) { drawCells(h ? WIDTH - x - w : x, y, w, high, piece, h ? DrawMirror : 0); }
static __attribute__((noinline)) void effect(int h, int x, int y, int frame) { inHalf(h, x, y, 32, 32, EffectPieces + frame * EffectRoom); }
static int idle(uint8_t h) { return (pictureCount + h * 4) >> 3; }   // the halves step in turn: never both in one picture
static int boomStep(uint8_t h) { return arena.boomHalf == h ? (arena.boomTime + 7) >> 3 : 0; }   // a lost figure: 2 the explosion, 1 its smoke, 0 gone
// halves: 1 left, 2 right, + 4 only the plate without its name, whose letters would be reads: from row 0 on the number, from NameBottom on all.
static void battleRows(int y0, int y1, uint8_t halves) {
  gfx_wait();
  for (uint8_t h = 0; h < 2; h++) {
    if (!(halves & 1 << h)) continue;
    const AWFighter &f = arena.fighters[h];
    uint8_t x0 = h * 64;
    setClip(halves & 4 && !y0 ? x0 + 46 : x0, y0, x0 + 64, y1);
    if (clipY0 >= clipY1) break;
    if (!(halves & 4)) screenRows(BacksStrip + (f.back + h * 14) * 8, x0, 64);
    int first = 3 - figures(f.health), step = idle(h);
    if (uint8_t(f.kind - 3) > 7 && f.kind != Airlift) step >>= 1;   // wheels and rotors step every 8 pictures, the rest every 16
    int piece = FighterPieces + ((f.side * KindCount + f.kind) * 4 + (step & 3)) * FighterRoom;
    // Ship, battleship and lander: one large ship whose rear the screen's edge cuts off. Every third of its health lost is an explosion on it.
    // The figure lost last blows up in its place: it is the slot before the first figure left.
    int boom = boomStep(h);
    unsigned ship = f.kind - FirstShip;
    if (ship < 3 && (first < 3 || boom > 1)) inHalf(h, f.dx - 2, 24, 64, 96, ShipPieces + ((f.side * 3 + ship) * 4 + (step & 3)) * ShipRoom);
    for (int i = first - (boom > 0); i < 3; i++) {
      int x = figureXY[i][0] + f.dx, y = figureXY[i][1];
      if (f.back == 13) y -= AirUp;
      if (i < first || ship >= 3) inHalf(h, x, y, 48, 48, i < first ? BoomPieces - BoomRoom + boom * BoomRoom : piece);
      if (ship < 3 && arena.fxFrame < SparkFrame) { if (i < 2) continue; y = ship == 1 ? 26 : 46; }   // one muzzle flash, at its gun
      if (i >= first && arena.fxFrame != NoFx && arena.fxHalf == h) effect(h, x + (arena.fxFrame < SparkFrame ? 24 : 8), y + 16, arena.fxFrame);   // muzzle flash at the front, sparks in the middle
    }
    if (clipY0 < PlateH) {
      drawCells(x0, 0, 64, PlateH, PlatePieces + ((f.side * 11 + f.health) * 8 + f.shields) * PlateRoom, 0);
      for (int i = f.health; i < arena.was[h]; i++) fillRect(x0 + 6 + i * 4, 14, 3, 4, 7);   // the health lost in this fight, in yellow
      textWhite = true;
      if (!(halves & 4)) printAt(x0 + 6, 4, sideName(f.side, TX(LOCA_player1), TX(LOCA_player2)));
    }
    textWhite = false;
  }
  setClip(0, y0, WIDTH, y1);
  if (arena.shotX != NoFx) effect(arena.fxHalf, arena.shotX, ShotY, ShotFrame);
  fillRect(63, 0, 2, HEIGHT, Black);   // the line between the halves
  noClip();
}
#include "Shots.h"
static void drawBattle() {
  uint8_t halves = 0;
  for (uint8_t i = 0; i < 2 && !halves; i++) {   // only a half that looks different from the last picture, one per picture, in turn
    uint8_t h = (pictureCount + i) & 1;
    AWFighter &f = arena.fighters[h];
    int look = f.health << 8 | (idle(h) & 7) | (f.dx & 3) << 3 | (arena.fxHalf == h ? arena.fxFrame & 7 : 7) << 5 | boomStep(h) << 12;
    if (look != f.shown) halves |= 1 << h;
    f.shown = look;
  }
  if (halves) battleRows(FightTop, FightBottom, halves);
  if (arena.shotX != NoFx) battleRows(ShotY, ShotY + 32, 3);   // the shot in flight
#ifdef CHSIM
  if (!halves && !shotUi.on) checkScreen(116, [] { battleRows(0, HEIGHT, 3); });   // else the other half may still wait
#endif
}

// n steps of the scene, a picture each. With A held 2 of 3 steps have no picture: 3 times as fast. A lost figure's
// explosion runs on by itself.
static void battlePictures(int n) {
  static uint8_t skip;
  for (; n; n--) {
    if (skip) skip--;
    else {
      drawBattle();
      shotOver();
      nextPicture();
      if (buttonsNow & A_BUTTON) skip = 2;
    }
    if (arena.boomTime) arena.boomTime--;
  }
}

// Half h fires at the other half, whose health counts down to `left`.
static void battleShot(uint8_t h, uint8_t left, bool fired = false) {   // fired: the shot was the charge's, only the hit is left
  AWFighter &s = arena.fighters[h], &t = arena.fighters[h ^ 1];
  if (!fired) playSound(SoundThump);
  arena.fxHalf = h;
  for (int i = 0; i < 16 && !fired; i++) {   // muzzle flash, recoil, then the shot flies across the middle
    if (i < 8) { arena.fxFrame = i / 4; s.dx = i < 4 ? -2 : -1; }
    else { arena.fxFrame = NoFx; s.dx = 0; arena.shotX = 32 + 4 * (i - 8); }
    battlePictures(1);
  }
  arena.shotX = NoFx;
  battleRows(ShotY, ShotY + 32, 3);
  playSound(SoundHit);
  arena.fxHalf = h ^ 1;
  for (int i = 0, k = 0, sp = 0; i < 24 || t.health > left; i++) {   // sparks, shake, health counts down
    arena.fxFrame = SparkFrame + sp;
    t.dx = i & 2 ? -1 : 1;
    if (k == 2 && t.health > left) {
      uint8_t before = figures(t.health);
      if (figures(--t.health) < before) {
        arena.boomHalf = h ^ 1;
        arena.boomTime = 16;
        playSound(t.health ? SoundHit : SoundDestroyed);
      }
      battleRows(0, PlateH, (2 >> h) + 4);
      battleRows(NameBottom, PlateH, (2 >> h) + 4);
    }
    if (++k == 3) { k = 0; sp ^= 1; }
    battlePictures(1);
  }
  t.dx = 0;
  arena.fxFrame = NoFx;
  battlePictures(20);
}

// The scene for a fight that fight() has decided: arena.fighters hold the health before it, the new health is
// `left0` for the attacker and `left1` for the defender. The counterattack plays when the attacker lost health.
static void battle(uint8_t left0, uint8_t left1) {
  arena.fxFrame = arena.shotX = NoFx;
  arena.boomTime = 0;
  for (uint8_t h = 0; h < 2; h++) arena.was[h] = arena.fighters[h].health;
  enter(AWScene::Battle);
  wipe(true);
  const int side = match.side;
  shotUi.on = leads.who[side] && !aiTurn;
  shotUi.time = shotUi.change = 0;
  int got = NoCharge;
  if (leads.who[side] && !leads.tried && leads.charge[side] < FullCharge) {   // the first attack of the turn charges the skill
    leads.tried = 1;
    if (aiTurn) addCharge((dice(8) + 2) / 3 - 1);   // the computer: 2, 1, 0 or -1, mostly 1 or 0, as an average player
    else got = shoot();
  }
  if (got == NoCharge) battlePictures(PicturesPerSecond);   // 1 s to see who fights where
  battleShot(0, left1, got != NoCharge);
  if (left0 < arena.fighters[0].health) battleShot(1, left0);
  if (shotUi.on && got > 0 && got != NoCharge && leads.charge[side] == FullCharge) readyBand();
  else do {   // A or B goes back to the map, PRESS B blinks
    drawBattle();
    shotOver();
    if (!(pictureCount & 31)) battleRows(PressY - 1, HEIGHT, 3);   // it comes or goes
    pressB(PressY);   // every time: a figure drawn again covers its upper rows
    nextPicture();
  } while (!(confirmed() || backed()));
  shotUi.on = false;
  enter(AWScene::Map);
}
