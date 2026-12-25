#pragma once
// Only in the simulator: counts what a picture costs, and script commands for tests (say ... in a script).
//   A n seed   an army of n units around the middle of the view, as many different pictures as there are
//   X          power off and on, on the map: the match is lost but the save stays
//   H side h   the health of a side's first unit
//   G x y      the camera jumps by x, y
//   F n        fog off (0) or on every other tile (1)
//   W n        the won missions, a bit each (on the start box)
//   E          ends the turn
//   V n        player n wins
//   U side k   the kind of a side's first unit
//   O side w c a side's character (1 to 8) and its charge
//   I c r      the first unit of the side whose turn it is goes to tile c, r, the camera too
//   J LABEL    prints what the skills change (hit, reach, sight)
//   D n        the dice start at n
//   Y LABEL    prints the state of the match: money, units, buildings
//   Z          sends the last picture's 20 ms of sound: 320 bytes, 16,000 a second (the play window)
//   R          the next picture is drawn from scratch
//   M LABEL    prints the counts since the last M: per picture on average and the most
#if defined(CHSIM) || defined(AWCYCLES)   // AWCYCLES: a board build for spikes/step3-out/cycles
#ifdef CHSIM
#include <stdlib.h>
#include <stdio.h>
struct AWCost { double reads, draw, all; };
static AWCost costSum, costMax;
static AWCount countMax;
static uint32_t shot, slow;
static AWCount before;
// Microseconds per unit of each count, see below.
constexpr double CostMap = 0.8, CostRestore = 0.05, CostSpan = 1.5, CostPiece = 20, CostPixel = 0.5, CostFixed = 1500, FlushTime = 8400;
// Microseconds from the counts. The numbers come from running the device build's code (spikes/step3-out/cycles).
static AWCost costOf(const AWCount &c) {
  double draw = c.map * CostMap + c.restored * CostRestore + c.spans * CostSpan + c.pieces * CostPiece + c.pixels * CostPixel;
  return { c.reads * 1000.0, draw, 0 };
}
void countPicture() {
  AWCount d = { count.reads - before.reads, count.map - before.map, count.restored - before.restored, count.spans - before.spans, count.pieces - before.pieces, count.pixels - before.pixels };
  before = count;
  AWCost c = costOf(d);
  c.draw += CostFixed;
  c.all = c.reads + c.draw + FlushTime;
  if (c.all > 33333) slow++;
  if (c.all > costMax.all) countMax = d;
  costSum.reads += c.reads; costSum.draw += c.draw; costSum.all += c.all;
  costMax.reads = max(costMax.reads, c.reads); costMax.draw = max(costMax.draw, c.draw); costMax.all = max(costMax.all, c.all);
  shot++;
}
#endif
#ifdef CHSIM
static bool powerOff, turnOver;
#endif
static int number(const char *&s) {   // atoi brings 300 bytes of RAM
  while (*s == ' ') s++;
  bool minus = *s == '-';
  int v = 0;
  for (s += minus; *s >= '0' && *s <= '9'; s++) v = v * 10 + *s - '0';
  return minus ? -v : v;
}
static bool __attribute__((unused)) testCommand(char cmd, const char *args) {
#ifdef CHSIM
  if (cmd == 'M') {
    double n = shot ? shot : 1;
    char s[400];
    snprintf(s, sizeof s, "%s: %u pictures, reads avg %.2f max %.0f, draw avg %.1f max %.1f ms, picture avg %.1f max %.1f ms, over 33 ms: %u | worst: map %u restored %u spans %u pieces %u box pixels %u\n",
             args, shot, costSum.reads / n / 1000, costMax.reads / 1000, costSum.draw / n / 1000, costMax.draw / 1000, costSum.all / n / 1000, costMax.all / 1000, slow,
             countMax.map, countMax.restored, countMax.spans, countMax.pieces, countMax.pixels);
    if (FILE *f = fopen(getenv("AWLOG") ? getenv("AWLOG") : "/dev/null", "a")) { fputs(s, f); fclose(f); }
    costSum = costMax = {}; countMax = {}; shot = slow = 0;
    return true;
  }
#endif
#ifdef CHSIM
  if (cmd == 'Y') {   // Y LABEL  prints the state of the match
    if (FILE *f = fopen(getenv("AWLOG") ? getenv("AWLOG") : "/dev/null", "a")) {
      fprintf(f, "%s: day %d side %d winner %d turn %d cursor %d,%d money %d %d leads %d:%d %d:%d on %d\n", args, match.day, match.side, winner, (int)turn, cursorC, cursorR, match.money[0], match.money[1], leads.who[0], leads.charge[0], leads.who[1], leads.charge[1], leads.on);
      for (int s = 0; s < 2; s++) { fprintf(f, "  units %d:", s + 1); for (int i = 0; i < match.unitCount[s]; i++) { AWUnit &u = match.units[s][i]; fprintf(f, " k%d@%d,%d h%d%s", u.kind(), u.c, u.r, u.health, u.moved ? "*" : ""); } fputc('\n', f); }
      fprintf(f, "  buildings:"); for (int i = 0; i < buildingCount; i++) { readBuilding(i); fprintf(f, " %d:k%d@%d,%d o%d c%d", i, bldKind, bldC, bldR, match.buildings[i].owner, match.buildings[i].capture); } fputc('\n', f);
      fclose(f);
    }
    return true;
  }
#endif
#ifdef CHSIM
  if (cmd == 'Z') { sim_out(heard, sizeof heard); return true; }
  if (cmd == 'X') return powerOff = true;
  if (cmd == 'E') return turnOver = true;
  if (cmd == 'I') { AWUnit &u = match.units[match.side][0]; u.c = number(args); u.r = number(args); setHigh(u); centerOnUnit(u); updateMapView(); return mapChanged = true; }
  if (cmd == 'D') { randomState = number(args); return true; }
  if (cmd == 'U') { int s = number(args) & 1; match.units[s][0].type = number(args); return mapChanged = true; }
  if (cmd == 'J') {   // what the skills change, for the first unit of each side: the hit, the hit back, the tiles it reaches, the tiles its side sees
    if (FILE *f = fopen(getenv("AWLOG") ? getenv("AWLOG") : "/dev/null", "a")) {
      const int s = match.side, was = selUnit, side = selSide; int reach = 0, sees = 0;
      selSide = s; selUnit = 0; floodRange(); rangeOn = false;
      for (int i = 0; i < RangeTiles; i++) reach += bitAt(rangeBits, i);
      for (int c = 0; c < mapW; c++) for (int r = 0; r < mapH; r++) sees += seenBy(s, c, r);
      fprintf(f, "J %s: hit %d back %d reach %d sees %d\n", args, damage(match.units[s][0], match.units[s ^ 1][0]), damage(match.units[s ^ 1][0], match.units[s][0], true), reach, sees);
      selSide = side; selUnit = was; fclose(f);
    }
    return true;
  }
  if (cmd == 'O') { int s = number(args) & 1; leads.who[s] = number(args); leads.charge[s] = number(args); return true; }
  if (cmd == 'V') { winner = number(args); return true; }
  if (cmd == 'W') { storyWon = number(args); return true; }
#endif
#ifdef CHSIM
  if (cmd == 'C') {   // C 1 starts the check, C LABEL prints and restarts it
    if (FILE *f = fopen(getenv("AWLOG") ? getenv("AWLOG") : "/dev/null", "a")) { fprintf(f, "%-22s compared %4u pictures, wrong %3u (%u pixels), marching pixels %u, not compared (work left) %u\n", args, checked, wrongPictures, wrongPixels, marching, skipped); fclose(f); }
    checking = true; checked = skipped = wrongPictures = wrongPixels = marching = 0;
    return true;
  }
#endif
  if (cmd == 'R') { drawAll = true; return true; }
  int a = number(args), b = number(args);
  if (cmd == 'H') { match.units[a & 1][0].health = b; mapChanged = true; return true; }
  if (cmd == 'G') { camX += a; camY += b; return true; }
  if (cmd == 'F') { for (uint16_t i = 0; i < mapH * 4; i++) fogBits[i] = a ? (i >> 2 & 1 ? 0xAA : 0x55) : 0; mapChanged = true; return true; }
  if (cmd == 'A') {
    match.unitCount[0] = match.unitCount[1] = 0;
    uint32_t rnd = b;
    for (int i = 0, dist = 0; i < a && dist < 30; dist++)   // rings around the cursor
      for (int c = 0; c < mapW && i < a; c++)
        for (int r = 0; r < mapH && i < a; r++) {
          if (abs(c - cursorC) + abs(r - cursorR) != dist) continue;
          uint8_t side = i & 1;
          AWUnit &u = match.units[side][match.unitCount[side]++];
          memset(&u, 0, sizeof u);
          rnd = rnd * 1103515245 + 12345;
          u.c = c; u.r = r; u.type = (i / 2 + (rnd >> 16 & 1) * 7) % KindCount; u.facing = i / 4 & 3;
          u.health = i % 5 ? 10 : 6; u.fortified = i % 7 == 0;
          i++;
        }
    mapChanged = true;
    return true;
  }
  return false;
}
#ifdef AWCYCLES
// Instead of the game: map 0 with armies, moved by the script of the instruction counter.
// AWCYCLES=2: the fog around the cursor also changes all the time. AWCYCLES=3: a unit is selected, range and arrow show.
#ifndef AWMAP
#define AWMAP 3   // BLIND DUEL on this card
#endif
static void measure() {
  scene = AWScene::Map;
#if AWCYCLES == 4   // One fight after the other, all kinds, B (every 40 pictures) ends one
  memset(&match, 0, sizeof match);
  match.aiSide = NoAI;
  loadMap(AWMAP);
  match.day = 1;
  playTheme(ThemeGame);
  camX = match.viewX[0];
  camY = match.viewY[0];
  updateMapView();
  testCommand('A', "12 3");
  for (uint8_t k = 0; ; k++) {
    refreshMap();
    for (uint8_t i = 0; i < 30; i++) { drawMap(); nextPicture(); }
    AWUnit &a = unitOf(0, 0), &d = unitOf(1, 0);
    a.type = k % KindCount;
    d.type = (k * 7 + 3) % KindCount;
    a.health = d.health = FullHealth;
#ifdef AWSHOT   // each one with the charge of the skill
    leads = { { Mira, Branka }, { AWSHOT, 0 }, 0, 0 };
#endif
    setFighter(0, 0, a);
    setFighter(1, 1, d);
    battle(FullHealth - 4, k & 1 ? 0 : 3);
  }
#endif
  memset(&match, 0, sizeof match);
  match.aiSide = NoAI;
  loadMap(AWMAP);
  playTheme(ThemeGame);
  match.day = 1;
  camX = match.viewX[0];
  camY = match.viewY[0];
  updateMapView();
  while (true) {
    drawMap();
#if AWCYCLES == 2
    if (!work.fog.jobs && !some(later)) { memset(fogBits, 0xFF, mapH * 4); refog(cursorC, cursorR); }
    fogWork();
#endif
    nextPicture();
    uint8_t c = cursorC, r = cursorR;
    panCamera();
    if (buttonsNow & START_BUTTON) testCommand('A', "12 3");
    if (buttonsNow & SELECT_BUTTON) testCommand('A', "48 7");
    if (buttonsNow == B_BUTTON) testCommand('G', camX < 0 ? "200 0" : "-200 0");
    if (buttonsNow == (B_BUTTON | A_BUTTON)) testCommand('F', "1");
    updateMapView();
#if AWCYCLES == 3
    if (buttonsNow & (START_BUTTON | SELECT_BUTTON)) { selSide = 0; selUnit = 3; floodRange(); turn = AWTurn::Selected; arrowOn = false; }
    if (turn == AWTurn::Selected && (cursorC != c || cursorR != r)) { newPath(); prepareCursor(); }
#endif
    (void)c; (void)r;
  }
}
#endif
#endif

#ifdef CHSIM   // The tables from the card are those of the headers (Tables.h). The last lines of the file: here the names mean the headers' again
#undef morePictures
#undef charTints
#undef fogSpots
#undef topBoxes
#undef instruments
#undef attackTable
#undef unitStats
#undef effects
#undef unitMove
#undef unitPrice
#undef unitSight
#undef shotOf
#undef shopOrder
static void checkTables() {
  bool same = true;
  same &= sizeof tables.morePictures == sizeof morePictures && !memcmp(tables.morePictures, morePictures, sizeof morePictures);
  same &= sizeof tables.charTints == sizeof charTints && !memcmp(tables.charTints, charTints, sizeof charTints);
  same &= sizeof tables.fogSpots == sizeof fogSpots && !memcmp(tables.fogSpots, fogSpots, sizeof fogSpots);
  same &= sizeof tables.topBoxes == sizeof topBoxes && !memcmp(tables.topBoxes, topBoxes, sizeof topBoxes);
  same &= sizeof tables.instruments == sizeof instruments && !memcmp(tables.instruments, instruments, sizeof instruments);
  same &= sizeof tables.attackTable == sizeof attackTable && !memcmp(tables.attackTable, attackTable, sizeof attackTable);
  same &= sizeof tables.unitStats == sizeof unitStats && !memcmp(tables.unitStats, unitStats, sizeof unitStats);
  same &= sizeof tables.effects == sizeof effects && !memcmp(tables.effects, effects, sizeof effects);
  same &= sizeof tables.unitMove == sizeof unitMove && !memcmp(tables.unitMove, unitMove, sizeof unitMove);
  same &= sizeof tables.unitPrice == sizeof unitPrice && !memcmp(tables.unitPrice, unitPrice, sizeof unitPrice);
  same &= sizeof tables.unitSight == sizeof unitSight && !memcmp(tables.unitSight, unitSight, sizeof unitSight);
  same &= sizeof tables.shotOf == sizeof shotOf && !memcmp(tables.shotOf, shotOf, sizeof shotOf);
  same &= sizeof tables.shopOrder == sizeof shopOrder && !memcmp(tables.shopOrder, shopOrder, sizeof shopOrder);
  if (!same) { fprintf(stderr, "the tables on the card are old: run tools/dxcard.py\n"); exit(1); }
}
#endif
