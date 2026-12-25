#pragma once
// The charge of the skill in the battle scene. The first attack of a turn changes it by 2, 1, 0 or -1, by the dice, for the player and the computer.
// ponytail: a stopgap since the charge game went (user, 2026-12-25), a new way to charge comes in its place.
static struct { bool on; int8_t change; uint8_t time; } chargeUi;   // the player attacks: the bar shows. What the attack brought shows for `time` pictures

static void chargeBar() { stamp(ChargeBar + (leads.charge[match.side] * 4 + chargeUi.change + 1) * 2, 0, 27, 11); }
// Over every picture of the player's attack.
static void chargeOver() {
  if (!chargeUi.on) return;
  chargeBar();
  if (chargeUi.time && !--chargeUi.time) chargeUi.change = 0;
}
static void addCharge(int n) {
  const int side = match.side, was = leads.charge[side];
  n = min(max(was + n, 0), FullCharge);
  leads.charge[side] = n;
  chargeUi.change = n - was;
  chargeUi.time = 75;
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
