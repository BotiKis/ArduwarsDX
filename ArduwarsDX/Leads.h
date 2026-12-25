#pragma once
// The characters outside the story: the bands with their portraits, and using a skill. Their state: AWLeads in Match.h. The picker and the VS screen: Title.h.
// What a skill does stands where it counts: damage, floodRange and seenBy in Rules.h, upkeep, capture and fight in Turn.h.
// All pictures come finished from the card (tools/charpics.py). Color 11 in them is a character's light color, in the VS screen 3 is the second one's.

// The armies in the colors of their characters: dark, and light too unless a band's portrait is there.
static void armyColors(bool light) {
  for (int s = 0; s < 2; s++) if (const int who = leads.who[s]) {
    gfx_pal[6 + s] = charTints[who - 1][0];
    if (light) gfx_pal[14 + s] = charTints[who - 1][1];
  }
  gfx_setPalette(gfx_pal, 16);
}
// The colors 8 (picker, VS screen) or 9 (the dark battle) of ColorsChar with those of characters who and other (0 to 7).
static __attribute__((noinline)) void leadColors(int set, int who, int other) {
  newColors(ColorsChar + set);
  gfx_pal[11] = charTints[who][1];
  gfx_pal[3] = charTints[other][1];
  gfx_setPalette(gfx_pal, 16);
}
// The band of a turn, with a character. say: 0 PLAYER 1, 1 YOUR TURN, 2 PLAYER 2, 3 ENEMY TURN, 4 the skill's name.
static __attribute__((noinline)) void leadBand(int who, int say) {
  gfx_wait();
  newColors(ColorsChar + who - 1);
  armyColors(false);
  band({ 1, 30, WIDTH - 2, 66, 0, 0 }, LeadFilm + ((who - 1) * 5 + say) * 76 * 9, 12, 2, -1);
}
// The side whose turn it is uses its skill: PATCH UP heals at once, the others work through skillOn.
static __attribute__((noinline)) void useSkill() {
  const int side = match.side, who = leads.who[side];
  leads.charge[side] = 0;
  leads.signal[side] |= SkillUsed;
  if (who == Tomas) for (int i = 0; i < match.unitCount[side]; i++) heal(unitOf(side, i), 2);
  playSound(SoundSkill);
  leadBand(who, 4);
  refreshMap();
}
