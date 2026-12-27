#pragma once
// The charge of the skill. The order SIGNAL fills it: any unit that has not moved may give up its turn for it. A full bar takes
// 5 + a quarter of the army of them, one with an enemy in sight near it counts double. The enemy sees that unit in its next turn (seenBy in Rules.h), its sandbags are gone.
constexpr int SignalNear = 4;

// The bar is full: a band of the turn's kind says ULTIMATE READY! B or A goes on.
static void readyBand() { playSound(SoundCaptured); leadBand(leads.who[match.side], 6); drawAll = true; }

static bool canSignal() { return leads.who[selSide] && leads.charge[selSide] < FullCharge; }
static __attribute__((noinline)) bool enemyNear() {
  for (int i = 0; i < enemyCount(); i++) if (!hidden(i) && distance(selected(), enemy(i)) <= SignalNear) return true;
  return false;
}
static __attribute__((noinline)) void signalNow() {
  InRoom<Room_map> in;   // for all the pictures
  AWUnit &u = selected();
  uint8_t &charge = leads.charge[selSide];
  const int all = 5 + match.unitCount[selSide] / 4;
  int n = (FullCharge + all - 1) / all;   // the army now: a filled bar never changes when it grows
  if (enemyNear()) n *= 2;
  n = min(n, FullCharge - charge);
  charge += n;
  leads.signal[selSide] |= SignalGiven;
  u.signaled = 1;
  u.moved = 1;
  u.fortified = 0;
  refreshMap();
  if (hurry() || (aiTurn && isFog(u.c, u.r))) return;
  playSound(SoundCaptured);
  for (int t = PicturesPerSecond; t--;) {
    drawMap();
    const int less = charge < FullCharge && !aiTurn && t >> 2 & 1 ? n : 0;   // the new steps blink
    charge -= less;
    barDrawn = false;
    nextPicture();
    charge += less;
  }
  if (!aiTurn && charge == FullCharge) readyBand();
}
