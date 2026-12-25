#pragma once
// The charge of the skill: the first attack of a turn waits for the player. A fires as always. B starts a small game, how well it goes fills the
// charge: 2, 1, 0 or -1. What there is to do depends on the unit: B on the impact, B on each hit of a burst, B stops a swinging sight, B held moves the
// landing mark, or 3 s of left and right to keep the sight on the enemy. The ring on the enemy: the smaller the harder, its cover makes it small.
// Everything is counted in steps of 2 pictures (40 ms). The right half is drawn anew in each, the hints come from the card (ShotHint).
enum : uint8_t { ShotImpact, ShotBurst, ShotAim, ShotHold, ShotDog };
static const uint8_t shotOf[KindCount] = { ShotBurst, ShotImpact, ShotBurst, ShotBurst, ShotBurst, ShotImpact, ShotImpact, ShotHold, ShotAim, ShotAim,
  ShotBurst, ShotDog, ShotAim, 0, ShotImpact, ShotHold, 0, ShotBurst, ShotImpact };
#define shotOf tables.shotOf
enum : uint8_t { HintCharge, HintImpact, HintEach, HintLock, HintHold, HintLetGo, HintStay, HintGood, HintPerfect, LeftFire, LeftEarly, LeftOff, LeftMissed };
constexpr uint8_t ShotTop = 40, HintTop = 112, NoCharge = 9;
static struct { bool on; int8_t change; uint8_t hint, time; } shotUi;   // the player attacks: the bar shows. What the shot brought shows for `time` pictures

static void shotHint(int n) {
  if (n < LeftFire) stamp(ShotHint + (n * 64 + tick()) * 2, 32, HintTop, 16);
  else stamp(ShotLeft + (n - LeftFire) * 2, 0, HintTop, 16);
}
static void chargeBar() { stamp(ChargeBar + (leads.charge[match.side] * 4 + shotUi.change + 1) * 2, 0, 27, 11); }
// Over every picture of the player's attack: the bar, and for a while what the shot brought.
static void shotOver() {
  if (!shotUi.on) return;
  chargeBar();
  if (!shotUi.time) return;
  if (--shotUi.time) return shotHint(shotUi.hint);
  shotUi.change = 0;
  battleRows(HintTop - 1, HEIGHT, 3);
}
static void addCharge(int n) {
  const int side = match.side, was = leads.charge[side];
  n = min(max(was + n, 0), FullCharge);
  leads.charge[side] = n;
  shotUi.change = n - was;
}
// How far a circle reaches in a row, from what it was in the row before: room is the square of it, -1 none.
static __attribute__((noinline)) int reachAt(int a, int room) {
  while ((a + 1) * (a + 1) <= room) a++;
  while (a >= 0 && a * a > room) a--;
  return a;
}
// A ring, 3 wide with a black edge, row by row: a and b are how far the outer and the inner circle reach there, as in drawDisc.
static __attribute__((noinline)) void shotRing(int x, int y, int r, int color) {
  for (int edge = 0; edge < 2; edge++) {
    const int out = r + 2 - edge, in = r - 3 + edge, c = (edge ? color : Black) * 0x11111111u;
    for (int j = -out, a = 0, b = -1; j <= out; j++) {
      a = reachAt(a, out * out + out - j * j);
      b = reachAt(b, in * in + in - j * j);
      span(y + j, x - a, x - b, 0, c);
      span(y + j, x + b + 1, x + a + 1, 0, c);
    }
  }
}
static void shotSight(int x, int y) { stamp(AimStamp + (x & 1) * 3, (x & ~1) - 48, y - 14, 30); }
static void shell(int x, int y) { fillRect(x - 3, y - 3, 6, 6, Black); fillRect(x - 2, y - 2, 4, 4, 7); }
static void muzzle(int frame) { arena.fxHalf = 0; arena.fxFrame = frame; battleRows(FightTop, HintTop, 1); chargeBar(); }
static int dice(int n) { return nextRandom() * n >> 8; }

// The game itself: what it brings, or NoCharge after A.
static __attribute__((noinline)) int shoot() {
  const AWFighter &e = arena.fighters[1];
  const int kind = shotOf[arena.fighters[0].kind], small = e.shields > 2 ? 2 : e.shields > 0, speed = dice(3), ring = 15 - 3 * small;
  const int figs = figures(e.health), count = kind == ShotBurst ? 2 + dice(4) : 1;
  const int perfect = kind < ShotAim ? 2 - (small > 1) : 6 - small * 2, good = kind < ShotAim ? 5 - small : ring;
  int px[5], py[5], hits[5], when = 42 - 10 * speed, f = dice(3);
  for (int i = 0; i < count; i++) {   // where the rings sit, a figure each, and when the hits come
    const int8_t *p = figureXY[3 - figs + f++ % figs];
    px[i] = 104 - p[0];
    py[i] = kind == ShotHold ? 84 : p[1] + 24 - (e.back == 13 ? AirUp : 0);
    hits[i] = when += dice(4);
    when += 17 - 3 * speed;
  }
  const int x = px[0], y = py[0], way = dice(3), pull = 16 + 6 * speed;
  int n = 0, hit = 0, exact = 0, hint = -1, land = 0, off = 0, wind = 0, turn = 4, mark = 66 * 16, result = NoCharge;
  int holding = 0;
  chargeBar();
  for (int t = -1; ; ) {   // -1: it waits
    const int want = t < 0 ? HintCharge : kind + 1 + (kind == ShotDog || holding);   // the hints stand in the order of the kinds
    sent();
    if (want != hint && !land) { battleRows(HintTop, HEIGHT, 3); if (t < 0) shotHint(LeftFire); hint = want; }
    if (t == 0 && kind < ShotAim) { muzzle(0); playSound(SoundThump); }
    if (t == 5 && kind < ShotAim) muzzle(NoFx);
    const bool on = t >= 0 && kind == ShotDog && abs(off) <= good * 16;
    if (on) { arena.fxHalf = 1; arena.fxFrame = SparkFrame + (t >> 1 & 1); }
    battleRows(FightTop, HintTop, 2);
    arena.fxFrame = NoFx;
    setClip(66, ShotTop, WIDTH, HintTop);
    int sx = x, sy = y;
    if (kind < ShotAim) {
      if (t > 6 && hits[n] > t) effect(0, px[n] - 18 - (hits[n] - t) * 4, py[n] - 16, ShotFrame);
      for (int i = count; i-- > n;) shotRing(px[i], py[i], ring, White);
      const int left = hits[n] - t;
      if (t >= 0 && left > 0) shotRing(px[n], py[n], min(ring + left, 39), 7);
    } else {
      shotRing(x, y, ring, on ? 12 : White);
      if (kind == ShotAim) { if (way != 1) sx += off >> 4; if (way) sy += off >> (3 + way); }
      else if (kind == ShotDog) sx += off >> 4;
      else {
        sx = mark >> 4;
        if (holding || land) stamp(ArcStamp + (sx - 66) * 5, 32, ShotTop, 50);
      }
      if (t >= 0 && (kind != ShotHold || holding || land)) shotSight(sx, sy);
      if (land) shell(sx, sy - land * 9);
    }
    noClip();
    if (!land) shotHint(hint);
    bool b = false, a = false;
    for (int i = 0; i < 2; i++) { nextPicture(); b |= justPressed(B_BUTTON); a |= justPressed(A_BUTTON); }
    if (land) { if (--land) continue; break; }
    if (t < 0) {
      if (a) break;
      if (!b) continue;
      playSound(SoundConfirm);
      t = 0;
      continue;
    }
    if (kind == ShotHold && !holding) { holding = b; continue; }
    t++;
    if (kind < ShotAim) {
      const int d = t - hits[n], miss = abs(d);
      if (!miss) playSound(SoundHit);
      if (b && d < -good) { result = -1; break; }
      if (!b && d <= good) continue;
      if (b && miss <= good) hit++;
      if (b && miss <= perfect) exact++;
      if (++n < count) continue;
      result = hit == count && exact * 2 >= hit ? 2 : hit * 2 > count;
      break;
    }
    if (kind == ShotDog) {
      hit += on;
      if (on && t % 5 == 0) playSound(SoundThump);
      if (!--turn) { turn = 20 + dice(16); wind = (nextRandom() & 128 ? 1 : -1) * (pull + dice(8)); }
      off = min(max(off + wind + (!!(buttonsNow & RIGHT_BUTTON) - !!(buttonsNow & LEFT_BUTTON)) * 48, -480), 480);
      if (t < 75) continue;
      result = hit > 59 ? 2 : hit > 39 ? 1 : hit > 21 ? 0 : -1;
      break;
    }
    bool stop = b;
    if (kind == ShotAim) {   // -26 to 26 and back, 4 times at most
      const int way = t * pull * 3 / 2;
      if (!stop) off = abs(way % (104 * 16) - 52 * 16) - 26 * 16;
      stop |= way > 208 * 16;
    } else {
      mark += pull;
      off = mark - x * 16;
      stop = !(buttonsNow & B_BUTTON) || mark > 126 * 16;
    }
    if (!stop) continue;
    const int d = abs(off) >> 4;
    result = d <= perfect ? 2 : d <= good ? 1 : d <= good + 10 ? 0 : -1;
    muzzle(0);
    playSound(SoundThump);
    land = 8;
  }
  muzzle(NoFx);
  battleRows(HintTop, HEIGHT, 3);
  if (result == NoCharge) return result;
  addCharge(result);
  shotUi.hint = result > 1 ? HintPerfect : result ? result > 0 ? HintGood : kind < ShotAim ? LeftEarly : LeftOff : LeftMissed;
  shotUi.time = 75;
  return result;
}

// The bar is full: the fight gets dark, the band of a turn slides over it, SKILL READY! B or A goes on.
static __attribute__((noinline)) void darkRows(int y0, int y1) {
  static const uint8_t dark[16] = { 0, 13, 2, 2, 13, 0, 2, 10, 0, 13, 13, 2, 10, 10, 0, 13 };
  for (uint8_t *p = (uint8_t *)gfx_fb + y0 * GFX_FB_STRIDE, *end = (uint8_t *)gfx_fb + y1 * GFX_FB_STRIDE; p < end; p++) *p = dark[*p & 15] | dark[*p >> 4] << 4;
}
static void readyBand() {
  const int who = leads.who[match.side];
  battleRows(0, HEIGHT, 3);
  darkRows(0, HEIGHT);
  leadColors(9, who - 1, 0);
  playSound(SoundCaptured);
  int t = 0;
  do {
    sent();
    if (t && t < 24) { battleRows(23, 39, 3); darkRows(23, 39); }
    const int n = ReadyFilm + ((who - 1) * 88 + t) * 9;
    stamp(n, 0, 23, 16);
    film(n + 2, 39, 50);
    if (t == 24) stamp(ReadyName + who * 2 - 2, 32, 89, 15);
    if (++t == 88) t = 24;
    nextPicture();
  } while (!(confirmed() || backed()));
}
