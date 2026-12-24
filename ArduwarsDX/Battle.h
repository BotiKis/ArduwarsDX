#pragma once
// The battle scene: the FX scene (see Battle.h there) on 128 rows, stand-in pictures and layout. The attacker stands in the left half, the defender in
// the right half, each on the background of its own tile. On top of each half a plate: health bar, number, a shield per point of cover.
// One figure per 3 or so health points. The attacker fires, the shot flies across, the defender's health counts down and its figures
// flicker out one by one. Then the counterattack, then back. The rules are decided in fight() (Turn.h) before the scene plays.
// Only the rows that change are drawn again. The backgrounds come straight from the card (8 blocks a half), the figures through the cache.
constexpr uint8_t ShotFrame = 2, SparkFrame = 3, NoFx = 255;
const int8_t figureXY[3][2] = { { -14, 40 }, { 14, 50 }, { 0, 68 } };   // in the left half, back to front. n figures use the last n
constexpr uint8_t FightTop = 28, FightBottom = 117, PlateH = 17, LabelY = 121;   // the rows of the figures, the plate, the names

static __attribute__((noinline)) uint8_t figures(uint8_t health) { return uint8_t(health * 3 + 9) / 10; }   // 10-7: 3, 6-4: 2, 3-1: 1

static void setFighter(uint8_t h, uint8_t side, const AWUnit &u) {
  AWFighter &f = arena.fighters[h];
  f.side = side;
  f.kind = u.kind();
  f.health = u.health;
  f.dx = 0;
  uint8_t b = buildingAt(u.c, u.r);
  bool plane = isPlane(f.kind);
  f.back = plane ? 13 : b == 255 ? terrainAt(u.c, u.r) : bldKind == 0 && ownerOf(b) == 2 ? 12 : 7 + (bldKind == Lab ? 1 : bldKind);   // a lab fights on the city's
  f.shields = plane ? 0 : coverAt(u.c, u.r) + (u.fortified ? FortifyBonus : 0);
}

static void effect(int16_t x, int16_t y, uint8_t frame, uint8_t how = 0) { drawCells(x, y, 32, 32, EffectPieces + frame * EffectRoom, how); }
static uint8_t idle(uint8_t h) { return (pictureCount + h * 4) >> 3; }   // the halves step in turn: never both in one picture
static void battleRows(int16_t y0, int16_t y1, uint8_t halves) {
  gfx_wait();
  for (uint8_t h = 0; h < 2; h++) {
    if (!(halves & 1 << h)) continue;
    const AWFighter &f = arena.fighters[h];
    uint8_t x0 = h * 64;
    setClip(x0, y0, x0 + 64, y1);
    if (clipY0 >= clipY1) break;
    screenRows(BacksStrip + f.back * 8, x0, 64);
    // The figure lost last flickers out in its place: it is the slot before the first figure left.
    uint8_t first = 3 - figures(f.health), step = idle(h);
    if (arena.boomTime & 2 && arena.boomHalf == h) first--;
    if (uint8_t(f.kind - 3) > 7 && f.kind != Airlift) step >>= 1;   // wheels and rotors step every 8 pictures, the rest every 16
    uint16_t piece = FighterPieces + ((f.side * KindCount + f.kind) * 4 + (step & 3)) * FighterRoom;
    for (uint8_t i = first; i < 3; i++) {
      int16_t x = figureXY[i][0] + f.dx, y = figureXY[i][1];
      if (h) x = WIDTH - x - 48;
      drawCells(x, y, 48, 48, piece, h ? DrawMirror : 0);
      if (arena.fxFrame != NoFx && arena.fxHalf == h) effect(x + (arena.fxFrame < SparkFrame ? (h ? -12 : 28) : 8), y + 12, arena.fxFrame, h ? DrawMirror : 0);   // muzzle flash at the front, sparks in the middle
    }
    if (clipY0 < PlateH) {
      drawCells(x0, 0, 64, PlateH, PlatePieces + f.shields * PlateRoom, 0);
      fillRect(x0 + 4, 4, f.health * 4, 4, White);
      textWhite = true;
      printNumber(x0 + 48, 4, f.health);
    }
    if (clipY1 > LabelY - 2) {   // YOU and ENEMY, or PLAYER 1 and PLAYER 2 in white on a black checker
      AWText label = f.side == match.aiSide ? TX(LOCA_enemy) : match.aiSide != NoAI ? TX(LOCA_you) : f.side ? TX(LOCA_player2) : TX(LOCA_player1);
      uint8_t w = textWidth(label, 3), lx = h ? WIDTH - w : 0;
      for (uint8_t y = LabelY - 2; y < HEIGHT; y++) span(y, lx, lx + w, y & 1 ? 0x0F0F0F0F : 0xF0F0F0F0, 0);
      textWhite = true;
      printAt(lx + 2, LabelY, label);
    }
    textWhite = false;
  }
  setClip(0, y0, WIDTH, y1);
  if (arena.shotX != NoFx) effect(arena.shotX, 62, ShotFrame, arena.fxHalf ? DrawMirror : 0);
  fillRect(63, 0, 2, HEIGHT, Black);   // the line between the halves
  noClip();
}
static void drawBattle() {
  uint8_t halves = 0;
  for (uint8_t h = 0; h < 2; h++) {   // only a half that looks different from the last picture
    AWFighter &f = arena.fighters[h];
    uint16_t look = f.health << 8 | (idle(h) & 7) | (f.dx & 3) << 3 | (arena.fxHalf == h ? arena.fxFrame & 7 : 7) << 5;
    if (arena.boomHalf == h) look |= (arena.boomTime & 2) << 12;
    if (look != f.shown) halves |= 1 << h;
    f.shown = look;
  }
  if (halves) battleRows(FightTop, FightBottom, halves);
  if (arena.shotX != NoFx) battleRows(62, 94, 3);   // the shot in flight
#ifdef CHSIM
  checkScreen(116, [] { battleRows(0, HEIGHT, 3); });
#endif
}

// n steps of the scene, a picture each. With A held 2 of 3 steps have no picture: 3 times as fast. A lost figure's
// flicker runs on by itself.
static void battlePictures(uint8_t n) {
  static uint8_t skip;
  for (; n; n--) {
    if (skip) skip--;
    else {
      drawBattle();
      nextPicture();
      if (buttonsNow & A_BUTTON) skip = 2;
    }
    if (arena.boomTime) arena.boomTime--;
  }
}

// Half h fires at the other half, whose health counts down to `left`.
static void battleShot(uint8_t h, uint8_t left) {
  AWFighter &s = arena.fighters[h], &t = arena.fighters[h ^ 1];
  playSound(SoundThump);
  arena.fxHalf = h;
  for (uint8_t i = 0; i < 16; i++) {   // muzzle flash, recoil, then the shot flies across the middle
    if (i < 8) { arena.fxFrame = i / 4; s.dx = i < 4 ? -2 : -1; }
    else { arena.fxFrame = NoFx; s.dx = 0; arena.shotX = h ? 64 - 4 * (i - 8) : 32 + 4 * (i - 8); }
    battlePictures(1);
  }
  arena.shotX = NoFx;
  battleRows(62, 94, 3);
  playSound(SoundHit);
  arena.fxHalf = h ^ 1;
  for (uint8_t i = 0, k = 0, sp = 0; i < 24 || t.health > left; i++) {   // sparks, shake, health counts down
    arena.fxFrame = SparkFrame + sp;
    t.dx = i & 2 ? -1 : 1;
    if (k == 2 && t.health > left) {
      uint8_t before = figures(t.health);
      if (figures(--t.health) < before) {
        arena.boomHalf = h ^ 1;
        arena.boomTime = 12;
        playSound(t.health ? SoundHit : SoundDestroyed);
      }
      battleRows(0, PlateH, 2 >> h);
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
  enter(AWScene::Battle);
  wipe(true);
  battlePictures(PicturesPerSecond);   // 1 s to see who fights where
  battleShot(0, left1);
  if (left0 < arena.fighters[0].health) battleShot(1, left0);
  do {   // A or B goes back to the map, PRESS B blinks
    drawBattle();
    battleRows(LabelY - 4, HEIGHT, 3);
    pressB(LabelY);
    nextPicture();
  } while (!(confirmed() || backed()));
  enter(AWScene::Map);
}
