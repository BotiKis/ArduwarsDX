#pragma once
// The charge of the skill. The order SIGNAL fills it: once a turn a unit that has not moved gives up its turn, 1 step, 2 with an enemy in sight
// near it. The enemy sees that unit in its next turn (seenBy in Rules.h), its sandbags are gone.
constexpr int SignalNear = 4;

// The bar is full: the map gets dark, the band of a turn slides over it, SKILL READY! B or A goes on.
static __attribute__((noinline)) void darkRows(int y0, int y1) {
  redrawPart({ camX, camY + y0, camX + WIDTH, camY + y1, 0 });
  noClip();
  static const uint8_t dark[16] = { 0, 13, 10, 2, 10, 2, 2, 0, 2, 13, 13, 10, 13, 13, 13, 10 };   // the map's colors in those of the dark battle
  for (uint8_t *p = (uint8_t *)gfx_fb + y0 * GFX_FB_STRIDE, *end = (uint8_t *)gfx_fb + y1 * GFX_FB_STRIDE; p < end; p++) *p = dark[*p & 15] | dark[*p >> 4] << 4;
}
static void readyBand() {
  const int who = leads.who[match.side];
  sent();
  wiping = true;   // other colors: without the top bar
  darkRows(0, HEIGHT);
  leadColors(who == Pip ? 11 : 9, who - 1, 0);
  playSound(SoundCaptured);
  int t = 0;
  do {
    sent();
    if (t && t < 24) darkRows(23, 39);
    const int n = ReadyFilm + ((who - 1) * 88 + t) * 9;
    stamp(n, 0, 23, 16);
    film(n + 2, 39, 50);
    if (t == 24) stamp(ReadyName + who * 2 - 2, 32, 89, 15);
    if (++t == 88) t = 24;
    nextPicture();
  } while (!(confirmed() || backed()));
  sent();
  loadColors(palettes + uint8_t(scene) * 32);
  wiping = false;
  drawAll = true;
}

static bool canSignal() { return leads.who[selSide] && leads.charge[selSide] < FullCharge && !(leads.signal[selSide] & SignalLost); }
static __attribute__((noinline)) void signalNow() {
  AWUnit &u = selected();
  uint8_t &charge = leads.charge[selSide];
  int n = 1;
  for (int i = 0; i < enemyCount(); i++) if (!hidden(i) && distance(u, enemy(i)) <= SignalNear) n = 2;
  n = min(n, FullCharge - charge);
  charge += n;
  leads.signal[selSide] |= selUnit + 1;
  u.moved = 1;
  u.fortified = 0;
  refreshMap();
  if (hurry() || (aiTurn && isFog(u.c, u.r))) return;
  playSound(SoundCaptured);
  for (int t = PicturesPerSecond; t--;) {
    drawMap();
    if (charge < FullCharge && !aiTurn) bar.charge = charge - (t >> 2 & 1) * n;   // the new steps blink
    nextPicture();
  }
  if (!aiTurn && charge == FullCharge) readyBand();
}
