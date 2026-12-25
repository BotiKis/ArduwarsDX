#pragma once
// The characters: the bands with their portraits, and using a skill. Their state: AWLeads in Match.h. The picker and the VS screen: Title.h.
// What a skill does stands where it counts: damage, floodRange and seenBy in Rules.h, upkeep, capture and fight in Turn.h.
// All pictures come finished from the card (tools/charpics.py). Color 11 in them is a character's light color, in the VS screen 3 is the second one's.

// Player 2's army in the colors of its character: dark, and light too unless a band's portrait is there. Player 1 stays light blue with
// every character (user, 2026-12-25): the map's light water has the same color.
// The accents of player 1's units have a number of their own, 2: its character's color, Mira's without one. Around a band it is the dark one, but Pip's shirt needs 2 there.
// Sable's units have white ones: only the menus are gray (user, 2026-12-25).
static __attribute__((noinline)) uint16_t accent(int who, bool light) { return light && who == Sable ? 0xFFFF : charTints[who - 1][light]; }
static void armyColors(bool light, int band) {
  if (band != Pip) gfx_pal[2] = accent(leads.who[0] ? leads.who[0] : Mira, light);
  if (const int who = leads.who[1]) {
    gfx_pal[7] = accent(who, false);
    if (light) gfx_pal[15] = accent(who, true);
  }
  gfx_setPalette(gfx_pal, 16);
}
// The colors 8 (picker), 9 (the dark battle), 10 (VS screen) or 11 (the dark battle with Pip, who has a color more) of ColorsChar with those of characters who and other (0 to 7).
static __attribute__((noinline)) void leadColors(int set, int who, int other) {
  newColors(ColorsChar + set);
  gfx_pal[11] = charTints[who][1];
  if (set == 10) gfx_pal[3] = charTints[other][1];
  gfx_setPalette(gfx_pal, 16);
}
// The band of a turn, with a character. say: 0 PLAYER 1, 1 YOUR TURN, 2 PLAYER 2, 3 ENEMY TURN, 4 the skill's name, 5 that it is over.
static __attribute__((noinline)) void leadBand(int who, int say) {
  gfx_wait();
  newColors(ColorsChar + who - 1);
  armyColors(false, who);
  band({ 1, 30, WIDTH - 2, 66, 0, 0 }, LeadFilm + ((who - 1) * 6 + say) * 76 * 9, 12, 2, -1);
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
}
// ULTIMATE in Command: the character left of the list and what the ultimate does, in the colors of its band. Side 2 has its accent in 15 as the strips
// and the bar, and the bar's gray: its pictures are numbered so (explainFace in bake.py).
static void explainColors() {
  const int side = match.side;
  gfx_wait();
  const uint16_t gray = gfx_pal[8];
  newColors(ColorsChar + leads.who[side] - 1);
  if (side) { gfx_pal[15] = gfx_pal[14]; gfx_pal[14] = gfx_pal[8]; gfx_pal[8] = gray; }
  armyColors(false, leads.who[side]);
}
static void explain() {
  const int n = ExplainFace + (match.side * 8 + leads.who[match.side] - 1) * 9;
  stamp(n, 0, 45, 59);
  film(n + 6, 104, 24);
}
