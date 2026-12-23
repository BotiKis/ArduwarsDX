#pragma once
// The battle scene, a simple stand-in: the attacker in the left half, the defender in the right half, drawn with their map
// pictures. One figure per 3 or so health points (1 to 3). The attacker fires, the shot flies across, the defender's health
// counts down and its figures flicker out one by one. Then the counterattack, then back to the map.
// ponytail: the FX game's battle art (48x48 units, a background per terrain, muzzle flash and sparks) comes later.
// The rules (damage and roll) are decided in fight() (Turn.h) before the scene plays.

const int8_t figureXY[3][2] = { { 2, 44 }, { 34, 52 }, { 16, 72 } };   // in the left half, back to front. n figures use the last n
constexpr uint8_t Ground = 60;   // the horizon's row

static __attribute__((noinline)) uint8_t figures(uint8_t health) { return uint8_t(health * 3 + 9) / 10; }   // 10-7: 3, 6-4: 2, 3-1: 1

static void setFighter(uint8_t h, uint8_t side, const AWUnit &u) {
  AWFighter &f = arena.fighters[h];
  f.side = side;
  f.kind = u.kind();
  f.health = u.health;
  f.dx = 0;
  f.shields = isPlane(f.kind) ? 0 : coverAt(u.c, u.r) + (u.fortified ? FortifyBonus : 0);
}

static void drawBattle() {
  gfx_wait();
  fillRect(0, 0, WIDTH, Ground, White);
  fillRect(0, Ground, WIDTH, HEIGHT - Ground, Light);
  for (uint8_t h = 0; h < 2; h++) {
    const AWFighter &f = arena.fighters[h];
    // The figure lost last flickers out in its place: it is the slot before the first figure left.
    uint8_t first = 3 - figures(f.health);
    if (arena.boomTime & 2 && arena.boomHalf == h) first--;
    for (uint8_t i = first; i < 3; i++) {
      int16_t x = figureXY[i][0] + f.dx;
      drawPiece(((f.side * KindCount + f.kind) * 2) * 8 + (pictureCount >> 3 & 7), h ? WIDTH - x - 24 : x, figureXY[i][1], h ? DrawMirror : 0);
    }
    uint8_t x0 = h * 64;
    fillRect(x0, 0, 64, 22, Black);   // the header: who, health, a square per point of cover
    textWhite = true;
    printAt(x0 + 4, 3, f.side ? TX(LOCA_player2) : TX(LOCA_player1));
    printNumber(x0 + 47, 12, f.health);
    textWhite = false;
    fillRect(x0 + 3, 11, 42, 6, Dark);
    fillRect(x0 + 4, 12, f.health * 4, 4, White);
    for (uint8_t i = 0; i < f.shields; i++) fillRect(x0 + 4 + i * 5, 18, 3, 3, Light);
  }
  if (arena.shotX != 255) fillRect(arena.shotX, 82, 6, 3, Black);
  fillRect(63, 0, 2, HEIGHT, Black);   // the line between the halves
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
  for (uint8_t i = 0; i < 16; i++) {   // recoil, then the shot flies across the middle
    if (i < 8) s.dx = i < 4 ? -2 : -1;
    else { s.dx = 0; arena.shotX = h ? 80 - 6 * (i - 8) : 42 + 6 * (i - 8); }
    battlePictures(1);
  }
  arena.shotX = 255;
  playSound(SoundHit);
  for (uint8_t i = 0; i < 24 || t.health > left; i++) {   // shake, health counts down
    t.dx = i & 2 ? -1 : 1;
    if (i % 3 == 2 && t.health > left) {
      uint8_t before = figures(t.health);
      if (figures(--t.health) < before) {
        arena.boomHalf = h ^ 1;
        arena.boomTime = 12;
        playSound(t.health ? SoundHit : SoundDestroyed);
      }
    }
    battlePictures(1);
  }
  t.dx = 0;
  battlePictures(20);
}

// The scene for a fight that fight() has decided: arena.fighters hold the health before it, the new health is
// `left0` for the attacker and `left1` for the defender. The counterattack plays when the attacker lost health.
static void battle(uint8_t left0, uint8_t left1) {
  arena.shotX = 255;
  arena.boomTime = 0;
  scene = AWScene::Battle;
  wipe(true);
  battlePictures(PicturesPerSecond / 2);   // to see who fights
  battleShot(0, left1);
  if (left0 < arena.fighters[0].health) battleShot(1, left0);
  do {   // A or B goes back to the map, PRESS B blinks
    drawBattle();
    if (pictureCount & 32) {
      fillRect(45, 119, 38, 6, Black);
      textWhite = true;
      printAt(47, 120, TX(LOCA_pressB));
      textWhite = false;
    }
    nextPicture();
  } while (!(confirmed() || backed()));
  wipe(false);
  scene = AWScene::Map;
}
