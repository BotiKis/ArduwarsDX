#pragma once
// The characters: the bands with their portraits, and using a skill. Their state: AWLeads in Match.h. The picker and the VS screen: Title.h.
// What a skill does stands where it counts: damage, floodRange and seenBy in Rules.h, upkeep, capture and fight in Turn.h.
// All pictures come finished from the card (tools/charpics.py). Color 11 in them is a character's light color, in the VS screen 3 is the second one's.

// Player 2's army in the colors of its character: dark, and light too unless a band's portrait is there. Player 1 stays light blue with
// every character (user, 2026-12-25): the map's light water has the same color.
// The accents of player 1's units have a number of their own, 2: its character's color, Mira's without one. Around a band it is the dark one, but Pip's shirt needs 2 there.
// Sable's units have white ones: only the menus are gray (user, 2026-12-25).
// All these sets come finished from the card, one for each pair of characters (leadSets in tools/dxcard.py): the game changes no single color.
// The band of a turn, with a character. say: 0 PLAYER 1, 1 YOUR TURN, 2 PLAYER 2, 3 ENEMY TURN, 4 the skill's name, 5 that it is over, 6 ULTIMATE READY!
static __attribute__((noinline)) void leadBand(int who, int say) {
  newColors(ColorsBand + (who - 1) * PairCount + pairOf());
  band(30, 66, LeadFilm + ((who - 1) * 7 + say) * 76 * 9, 12, 2, -1);
}
// The leaders talk: at one of these moments the one it happens to says a line, over the dark map, until B or A. Not always, and after a line none for TalkPause days.
// Against the computer only. The lines are finished pictures (tools/talk.py, Assets/Story/talk.txt).
enum : uint8_t { TalkLost, TalkUltimate, TalkDanger };
constexpr int TalkPause = 20, TalkLines = 6, DangerNear = 4;   // DangerNear: tiles from an enemy unit to the HQ
static __attribute__((noinline)) void talk(int side, int moment) {
  const int chance = moment == TalkUltimate ? 128 : 64;   // of 256. The other two come more often
  if (!Talk || match.aiSide == NoAI || winner || hurry() || match.day < kept.talkDay || match.day > 127 - TalkPause || nextRandom() >= chance) return;
  kept.talkDay = match.day + TalkPause;   // it holds 127 at most: none after day 107
  int who = leads.who[side];
  if (!who) who = side ? Foes[match.mission - 1] : Mira;   // the first missions
  const int n = (who - 1) * 3 + moment, line = n * TalkLines + pictureCount % TalkLines;
  InRoom<Room_map> in;
  newColors(ColorsBand + (who - 1) * PairCount + pairOf());
  wiping = true;   // its colors are not those of the top bar
  openCard(false);
  do {
    drawScene();
    cardHit = false;
    film(TalkFilm + line * 5, 92, 36);
    stamp(TalkFace + (n * 2 + side) * 10, side * 32, 12, 94);
    printGray = pictureCount & 16 ? White : Black;
    printCharAt(118, 119, '&');
    printGray = Black;
    nextPicture();
  } while (!(closed() || hurry()));
  sent();
  sceneColors();
  wiping = false;
  spot = 0;
  refreshMap();
}
// As a side's turn starts: an enemy unit it sees stands close to its HQ.
static void talkDanger() {
  const int side = match.side;
  if (!Talk || enemyHQ(side ^ 1) >= buildingCount) return;
  const int c = bldC, r = bldR;
  for (int i = 0; i < match.unitCount[side ^ 1]; i++) {
    const AWUnit &u = unitOf(side ^ 1, i);
    if (dist(u.c, u.r, c, r) <= DangerNear && seenBy(side, u.c, u.r)) { talk(side, TalkDanger); return; }
  }
}
// The side whose turn it is uses its skill: PATCH UP heals at once, the others work through skillOn.
static __attribute__((noinline)) void useSkill() {
  const int side = match.side, who = leads.who[side];
  leads.charge[side] = 0;
  leads.signal[side] |= SkillUsed;
  if (who == Tomas) patched = 2 * PicturesPerSecond;
  if (who == Tomas) for (int i = 0; i < match.unitCount[side]; i++) heal(unitOf(side, i), 2);
  playSound(SoundSkill);
  leadBand(who, 4);
  refreshMap();
  if (Talk) talk(side, TalkUltimate);
}
// ULTIMATE in Command: the character left of the list and what the ultimate does, in the colors of its band. Side 2 has its accent in 15 as the strips
// and the bar, and the bar's gray: its pictures are numbered so (explainFace in bake.py).
static void explainColors() {
  gfx_wait();
  newColors(ColorsExplain + match.side * PairCount + pairOf());
}
static void explain() {
  const int n = ExplainFace + (match.side * Leads + leads.who[match.side] - 1) * 9;
  stamp(n, 0, 45, 59);
  film(n + 6, 104, 24);
}
