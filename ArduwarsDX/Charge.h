#pragma once
// The charge of the skill. The order SIGNAL fills it: once a turn a unit that has not moved gives up its turn, 1 step, 2 with an enemy in sight
// near it. FreeSignals: any number of units, a full bar takes 5 + a quarter of the army of them, half with an enemy near. The enemy sees that unit in its next turn (seenBy in Rules.h), its sandbags are gone.
constexpr int SignalNear = 4;

// The bar is full: a band of the turn's kind says ULTIMATE READY! B or A goes on.
static void readyBand() { playSound(SoundCaptured); leadBand(leads.who[match.side], 6); drawAll = true; }

static bool canSignal() { return leads.who[selSide] && leads.charge[selSide] < FullCharge && (FreeSignals || !(leads.signal[selSide] & SignalLost)); }
static __attribute__((noinline)) bool enemyNear() {
  for (int i = 0; i < enemyCount(); i++) if (!hidden(i) && distance(selected(), enemy(i)) <= SignalNear) return true;
  return false;
}
static __attribute__((noinline)) void signalNow() {
  AWUnit &u = selected();
  uint8_t &charge = leads.charge[selSide];
  int n = 1;
  if (FreeSignals) { const int all = 5 + match.unitCount[selSide] / 4; n = (FullCharge + all - 1) / all; u.signaled = 1; }   // the army now: a filled bar never changes when it grows
  if (enemyNear()) n *= 2;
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
