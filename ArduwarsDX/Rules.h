#pragma once
// Move rules on the square grid, the move range of a selected unit, the path to the cursor,
// and how the range and the movement arrow are drawn.

// Unit kinds: see Match.h. Move distance per kind, from the old game.
// Planes fly: 1 more than the old game, and the ground under them costs nothing (flood). The AIRLIFT stays at 8, the move window's limit.
static_assert(KindCount == Kinds, "Tables.h");
const uint8_t unitMove[KindCount] = { 3, 2, 5,  6, 7, 4, 4, 3, 3, 4,  6, 8, 5, 8,  5, 6, 6, 6, 3 };
#define unitMove tables.unitMove
// The sounds of a kind (Music.h): how it moves, from SoundFoot on (foot, wheels and tracks, helicopter, plane, ship), * 16 + its weapon, from SoundGun on
// (machine gun, cannon, big gun, rocket, bomb).
const uint8_t unitSounds[KindCount] = { 0x00, 0x03, 0x00,  0x10, 0x10, 0x11, 0x11, 0x12, 0x13, 0x13,  0x20, 0x30, 0x34, 0x20,  0x42, 0x42, 0x40, 0x40, 0x02 };
#define unitSounds tables.unitSounds

// Terrain kinds (tools/mapconv.py): 0 Plains, 1 Forest, 2 Mountain, 3 Sea, 4 Shore, 5 Road, 6 Hill.
// The move range adds 7: a shipyard, land for land units and water for ships.
// Where each class of unit may go, one bit per terrain kind.
// ponytail: other buildings are not checked. A ship may enter a building that stands on water.
constexpr uint8_t Shipyard = 7;
// Move classes: 0 foot (and the BULWARK), 1 wheels, 2 air, 3 ship.
static __attribute__((noinline)) uint8_t moveClass(uint8_t kind) { return kind < 3 || kind == Bulwark ? 0 : kind < FirstPlane ? 1 : kind < FirstShip ? 2 : 3; }
// A foot unit: SOLDIER, MECH, SPECOPS and the BULWARK. They capture and ride in an ASSIST or AIRLIFT.
static bool isFoot(uint8_t kind) { return !moveClass(kind); }
const uint8_t classTerrain[4] = { 0b11100111, 0b11100011, 0b11111111, 0b10011000 };
static uint8_t terrainBits(uint8_t kind) { return classTerrain[moveClass(kind)]; }

// Price per kind in hundreds, and sight in tiles, from Arduwars 1.1.
const uint8_t unitPrice[KindCount] = { 10, 30, 60,  40, 50, 60, 120, 60, 60, 150,  90, 150, 220, 80,  120, 180, 100, 90, 30 };
#define unitPrice tables.unitPrice
const uint8_t unitSight[KindCount] = { 2, 1, 3,  4, 2, 2, 2, 2, 3, 3,  4, 5, 4, 3,  4, 5, 2, 3, 2 };
#define unitSight tables.unitSight

// Building i on the SD card: its tile and kind.
uint8_t bldC, bldR, bldKind;
static void readBuilding(uint8_t i) {
  seekBuilding(i);
  bldC = cardByte();
  bldR = cardByte();
  bldKind = cardByte() & 15;
}

// The HQ of the other side than `side`: its index, its tile in bldC, bldR. A story map may have none: buildingCount.
static __attribute__((noinline)) uint8_t enemyHQ(uint8_t side) {
  uint8_t hq = 0;
  do readBuilding(hq); while ((bldKind || ownerOf(hq) == uint8_t(side + 1)) && ++hq < buildingCount);
  return hq;
}

// The building on tile (c, r): its index, 255 for none. bldKind gets its kind.
static uint8_t buildingAt(uint8_t c, uint8_t r) {
  int sum = c + r, i = cardPeek(mapFirstBuilding + sum);
  seekBuilding(i);
  for (; i < buildingCount; i++) {
    uint8_t bc = cardByte(), br = cardByte(), kind = cardByte() & 15;
    card16();
    card16();
    if (uint8_t(bc + br) > sum) break;
    if (bc == c && br == r) { bldKind = kind; return i; }
  }
  return 255;
}

// ---- Combat, numbers from the old game ----

// Per kind: attack (damage to a full health Soldier on plains), reach (attack range in grid steps),
// defense (each point takes 10% off a hit).
const uint8_t unitStats[KindCount][3] = {
  {2,1,1}, {5,1,1}, {6,1,1},
  {5,1,2}, {2,1,2}, {7,1,3}, {11,1,4}, {6,3,2}, {6,4,2}, {8,4,2},
  {6,1,0}, {9,1,1}, {11,1,1}, {0,0,2},
  {8,1,2}, {9,3,3}, {0,0,2}, {6,1,1}, {2,1,6},
};
#define unitStats tables.unitStats
static __attribute__((noinline)) uint8_t unitStat(uint8_t kind, uint8_t i) { return unitStats[kind][i]; }
static uint8_t unitReach(uint8_t kind) { return unitStat(kind, 1); }

// Who can hit whom: per attacker 24 bits (room for 24 kinds), one per defender, kind 0 first. HITS adds a 4th byte,
// the classes those bits reach, for the computer's buying (AI.h).
// The AIRLIFT hits nothing and is hit like a Heli, the LANDER hits nothing and is hit like a Cruiser. The GUNBOAT hits ships only
// and is hit like a Cruiser, the BULWARK hits like an ASSIST and is hit like a vehicle.
constexpr uint32_t kindRange(uint8_t from, uint8_t end) { return (0xFFFFFFUL >> from) & ~(0xFFFFFFUL >> end); }
constexpr uint8_t HitsLand = 1, HitsPlane = 2, HitsShip = 4, HitsSoldiers = 8;   // land: the vehicles from the ROCKET on
#define HITS(m) { uint8_t((m) >> 16), uint8_t((m) >> 8), uint8_t(m), uint8_t(((m) & kindRange(8, FirstPlane) ? HitsLand : 0) \
  | ((m) & kindRange(FirstPlane, FirstShip) ? HitsPlane : 0) | ((m) & kindRange(FirstShip, KindCount) ? HitsShip : 0) \
  | ((m) & kindRange(0, 8) ? HitsSoldiers : 0)) }
const uint8_t attackTable[KindCount][4] = {
  HITS(0b111111111110011111100000UL), HITS(0b111111111110011111100000UL), HITS(0b111111111100001111100000UL),
  HITS(0b111111111100001111100000UL), HITS(0b111111111100001111100000UL), HITS(0b111111111100001111100000UL), HITS(0b111111111100001111100000UL), HITS(0b111111111100001111100000UL), HITS(0b000000000011111111000000UL), HITS(0b111111111111111111100000UL),
  HITS(0b111111111111111111100000UL), HITS(0b000000000011110000000000UL), HITS(0b111111111111111111100000UL), HITS(0UL),
  HITS(0b000000000011111111000000UL), HITS(0b111111111111111111100000UL),
  HITS(0UL), HITS(0b000000000000001111000000UL), HITS(0b111111111100001111100000UL),
};
#define attackTable tables.attackTable

constexpr uint8_t FullHealth = 10;
constexpr uint8_t FortifyBonus = 2;   // extra defense behind sandbags, the same as a hill

// The terrain kind of tile (c, r).
static uint8_t terrainAt(uint8_t c, uint8_t r) {
  return gridByte(c, r, mapGrid) & 7;   // 8: a bridge (liftAt)
}

// Cover on tile (c, r) for ground units and ships: HQ 3, other buildings 2, mountain 3, hill 2, forest 1.
static uint8_t coverAt(uint8_t c, uint8_t r) {
  if (buildingAt(c, r) != 255) return bldKind ? 2 : 3;
  uint8_t terrain = terrainAt(c, r);
  return terrain == 1 ? 1 : terrain == 6 ? 2 : terrain == 2 ? 3 : 0;
}

// The planned damage of `a` on `d`: attack scaled by health (rounded up), less 10% per point of defense,
// cover and Fortify (to the nearest), at least 1. 0 when `a` can not hit `d`. Planes get no cover.
// The skill of the side whose turn it is counts for its attacks, not for the hit back (back): Mira hits as if at full health, Orm leaves
// 1 of the cover and hits 1 harder, Branka hits 2 harder on 8 or more health. The other side's Pip takes 1 off, never below 1.
static uint8_t damage(const AWUnit &a, const AWUnit &d, bool back = false) {
  int ak = a.kind(), dk = d.kind();
  if (!(attackTable[ak][dk >> 3] >> (~dk & 7) & 1)) return 0;
  const int skill = back ? 0 : skillOn(match.side);
  int num = unitStat(ak, 0) * (skill == Mira ? FullHealth : a.health) + (FullHealth - 1), hit = num / FullHealth;
  int cover = d.fortified ? FortifyBonus : 0;
  if (dk < FirstPlane || dk >= FirstShip) cover += coverAt(d.c, d.r);
  if (skill == Orm && cover > 1) cover = 1;
  hit = max(hit - (hit * (unitStat(dk, 2) + cover) + 5) / 10, 1);
  if (skill == Orm) hit++;
  if (skill == Branka && d.health > 7) hit += 2;
  if (!back && hit > 1 && skillOn(match.side ^ 1) == Pip) hit--;
  return hit;
}

// A real hit: 1 less (1 in 4), as planned (2 in 4) or 1 more (1 in 4), never below 1.
// Multiply by 5, add 1: visits all 256 numbers before it repeats. startTurn mixes in the time of a key press.
uint8_t randomState;
static __attribute__((noinline)) uint8_t nextRandom() { return randomState = randomState * 5 + 1; }
static uint8_t rollDamage(uint8_t hit) {
  uint8_t roll = nextRandom() >> 6;
  if (roll == 0 && hit > 1) hit--;
  if (roll == 3) hit++;
  return hit;
}

// Grid steps between two tiles.
static __attribute__((noinline)) uint8_t dist(uint8_t c0, uint8_t r0, int c1, uint8_t r1) {
  int dc = c0 - c1, dr = r0 - r1;
  if (dc < 0) dc = -dc;
  if (dr < 0) dr = -dr;
  return dc + dr;
}
static __attribute__((noinline)) uint8_t distance(const AWUnit &a, const AWUnit &b) { return dist(a.c, a.r, b.c, b.r); }

// Moves left after leaving a tile with `left` moves: forests and hills cost 1 more,
// a mountain leaves at most 2, every step costs 1.
constexpr uint8_t Dock = 8;   // in the move window: an own carrier the selected unit may board. It ends the move.
static uint8_t leftAfter(uint8_t terrain, uint8_t left) {
  if (terrain == Dock) return 0;
  if (terrain == 2 && left > 2) left = 2;
  uint8_t cost = 1 + (terrain == 1 || terrain == 6);
  return left > cost ? left - cost : 0;
}

// The range lives in a window around the unit, big enough for the longest move (7, plus 1 on a road).
// Per tile: one bit "reached" and 2 bits "came from" (grid direction of the step into it).
constexpr uint8_t RangeSize = 17, RangeHalf = 8;
constexpr uint16_t RangeTiles = RangeSize * RangeSize;
uint8_t rangeBits[(RangeTiles + 7) / 8];
uint8_t rangeFrom[(RangeTiles + 3) / 4];
int8_t rangeC, rangeR;        // grid tile of window tile (0, 0)
uint8_t selUnit;              // the selected unit (its side: selSide, Match.h)
uint8_t startC, startR;       // where it stood
bool startFortified;          // fortified when selected: a walk takes the sandbags, Cancel gives them back

// Grid directions: c+1, r+1, c-1, r-1. On screen: down right, down left, up left, up right.
// Per direction the step in c, then in r.
const int8_t dirCR[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };

// The path from the selected unit to the cursor: grid directions, step by step.
constexpr uint8_t MaxPath = 9;
uint8_t pathDir[MaxPath], pathLength;

static bool inRange(uint8_t c, uint8_t r) {
  unsigned wc = c - rangeC, wr = r - rangeR;
  if (wc >= RangeSize || wr >= RangeSize) return false;
  int i = wr * RangeSize + wc;
  return bitAt(rangeBits, i);
}

// The unit of a side on a grid tile: its index, 255 for none.
static __attribute__((noinline)) uint8_t unitAt(uint8_t side, uint8_t c, uint8_t r) { return findUnit(side, c, r, 0); }

// Who stands on a grid tile: 0 nobody, 1 player 1, 2 player 2.
static uint8_t unitOn(uint8_t c, uint8_t r) {
  return unitAt(0, c, r) != 255 ? 1 : unitAt(1, c, r) != 255 ? 2 : 0;
}

// Building b belongs to the selected unit's side.
static __attribute__((noinline)) bool mine(uint8_t b) { return ownerOf(b) == uint8_t(selSide + 1); }
// The building under unit u if it can take it: u is infantry and the building not its side's. 255: none.
static __attribute__((noinline)) int toTake(const AWUnit &u) {
  int b = isFoot(u.kind()) ? buildingAt(u.c, u.r) : 255;
  return b != 255 && mine(b) ? 255 : b;
}
// An enemy unit the side whose turn it is does not know about: in its fog, or for the AI not seen this turn.
// Enemy unit i. Units inside a carrier are always hidden.
static __attribute__((noinline)) bool hidden(uint8_t i) {
  AWUnit &e = enemy(i);
  return inside(selSide ^ 1, i) || (aiTurn ? !e.seen : isFog(e.c, e.r));
}

// Flood scratch in the 1 KB scratch buffer (Device.h), for the window around rangeC, rangeR. Rows of 18 bytes: a pad tile
// "off the map" after each row, and a pad row above and below the terrain, so a step out of the window
// always lands on a pad. ground: terrain kind, 15 off the map. left: moves left, 0 not reached.
// A tile with an enemy unit the mover knows about has left 255: nothing reaches it. 648 bytes.
constexpr uint8_t Stride = RangeSize + 1;
constexpr uint16_t WinBytes = RangeSize * Stride, ScratchBytes = 2 * WinBytes + 2 * Stride;
constexpr uint16_t Center = RangeHalf * Stride + RangeHalf;
static uint8_t *groundAt() { return workArea() + Stride; }
static uint8_t *leftAt() { return workArea() + WinBytes + 2 * Stride; }
const int8_t step18[4] = { 1, Stride, -1, -Stride };
const int8_t step17[4] = { 1, RangeSize, -1, -RangeSize };

static_assert(ScratchBytes <= 3 * SlotSize, "the move window must fit the scratch buffer");

// The selected unit may board own unit i: a foot unit into an empty ASSIST or AIRLIFT, a land unit into a
// LANDER with room (it takes 2). A loaded ASSIST boards nothing.
static bool canBoard(uint8_t i) {
  AWUnit &u = selected(), &o = unitOf(selSide, i);
  uint8_t k = o.kind(), uk = u.kind();
  if (uk == Bulwark) uk = 0;   // it rides like a SOLDIER
  if (!capacity(k) || i == selUnit || inside(selSide, i)) return false;
  uint8_t limit = k == Lander ? FirstPlane : 3;   // of the carriers only the ASSIST is under it
  if (uk >= limit || (uk == Assist && loadOf(selSide, u.c, u.r))) return false;
  uint8_t first = cargoAt(selSide, o.c, o.r, 0);
  return first == 255 || (k == Lander && cargoAt(selSide, o.c, o.r, first + 1) == 255);
}

// Terrain, units and buildings of the window, as the selected unit's side knows them.
static __attribute__((noinline)) void fillWindow() {
  uint8_t *ground = groundAt(), *left = leftAt();
  memset(workArea(), 15, WinBytes + 2 * Stride);
  memset(left, 0, WinBytes);
  for (int r = 0; r < RangeSize; r++)
    for (int c = 0; c < RangeSize; c++)
      if (unsigned(c + rangeC) < mapW && unsigned(r + rangeR) < mapH) ground[r * Stride + c] = terrainAt(c + rangeC, r + rangeR);
  // units: enemies hidden in the fog do not block, running into one is an ambush
  for (int i = 0; i < buildingCount; i++) {
    readBuilding(i);
    unsigned wc = bldC - rangeC, wr = bldR - rangeR;
    if (bldKind == 4 && wc < RangeSize && wr < RangeSize) ground[wr * Stride + wc] = Shipyard;
  }
  for (uint8_t side = 0; side < 2; side++)
    for (int i = 0; i < match.unitCount[side]; i++) {
      AWUnit &o = unitOf(side, i);
      unsigned wc = o.c - rangeC, wr = o.r - rangeR;
      if (wc >= RangeSize || wr >= RangeSize) continue;
      int t = wr * Stride + wc;
      if (side == selSide) {
        if (canBoard(i)) ground[t] = Dock;
      } else if (!hidden(i)) left[t] = 255;
    }
}

// Floods `moves` from the window's center (fillWindow first) with the rules of a unit of `kind`.
// Tiles are taken in order of most moves left, so each tile spreads once. A tile with m moves left is at most
// moves - m steps away: only that box is searched. Own units can be passed, the other side's units block.
// Keeps the reached tiles in rangeBits and the step into each in rangeFrom.
static void flood(int moves, int kind) {
  uint8_t *ground = groundAt(), *left = leftAt();
  memset(rangeBits, 0, sizeof(rangeBits));
  setBit(rangeBits, RangeTiles / 2);   // the center
  left[Center] = moves;
  uint8_t allowed = terrainBits(kind), flies = isPlane(kind);
  for (int m = moves; m > 0; m--) {
    int k = moves - m;
    if (k > RangeHalf) k = RangeHalf;
    int lo = RangeHalf - k, hi = RangeHalf + k;
    for (int wr = lo; wr <= hi; wr++)
      for (int wc = lo; wc <= hi; wc++) {
        int i = wr * Stride + wc;
        if (left[i] != m) continue;
        uint8_t l = leftAfter(flies ? 0 : ground[i], m);
        if (!l) continue;
        for (int d = 0; d < 4; d++) {
          int n = i + step18[d];
          uint8_t g = ground[n];
          if (g > Dock || (g != Dock && !(allowed >> g & 1)) || l <= left[n]) continue;
          left[n] = l;
          int t = wr * RangeSize + wc + step17[d];
          uint8_t shift = (t & 3) * 2;
          rangeFrom[t / 4] = (rangeFrom[t / 4] & ~(3 << shift)) | d << shift;
          setBit(rangeBits, t);
        }
      }
  }
}

// The move range of the selected unit: rangeBits (reached) and rangeFrom.
static void floodRange() {
  AWUnit &u = selected();
  startC = u.c;
  startR = u.r;
  rangeC = int8_t(u.c) - RangeHalf;
  rangeR = int8_t(u.r) - RangeHalf;
  fillWindow();
  int moves = unitMove[u.kind()] + 1;
  if (skillOn(match.side ^ 1) == Pip) moves = moves / 2 + 1;   // JAMMED: half as far, rounded up
  if (groundAt()[Center] == 5 && !isPlane(u.kind())) moves++;   // starting on a road gives one more, not to a plane
  if (unloading) { moves = 2; groundAt()[Center] = 0; }   // out of a carrier: one step onto any tile it can stand on
  // Own units inside the range stay inside the outline, but the unit can not stop on them (canStop).
  flood(moves, u.kind());
  rangeOn = true;
}

// The unit may end its move on a reached tile where nobody stands, or where it stood, or on a carrier
// it may board. An enemy hidden in the fog looks like nobody.
static bool canStop(uint8_t c, uint8_t r) {
  if (!inRange(c, r)) return false;
  if (c == startC && r == startR) return true;
  uint8_t own = unitAt(selSide, c, r);
  if (own != 255) return canBoard(own);
  return unitAt(selSide ^ 1, c, r) == 255 || isFog(c, r);
}

// Cuts the path at an enemy hidden in the fog: the unit stops on the last tile before it where
// nobody stands. Returns true for an ambush.
static bool cutAtAmbush() {
  uint8_t c = startC, r = startR, free = 0;
  for (int i = 0; i < pathLength; i++) {
    const int8_t *step = dirCR[pathDir[i]];
    c += step[0];
    r += step[1];
    uint8_t who = unitOn(c, r);
    if (who == uint8_t(2 - selSide)) { pathLength = free; return true; }
    if (!who) free = i + 1;
  }
  return false;
}


// Enemy unit i is a target of the selected unit: in reach, known and it can be hit. A unit next to it is
// always seen (the fog after a walk may still be catching up).
static bool isTarget(uint8_t i) {
  AWUnit &u = selected(), &e = enemy(i);
  uint8_t d = distance(u, e);
  return d <= unitReach(u.kind()) && !inside(selSide ^ 1, i) && (d == 1 || !hidden(i)) && damage(u, e);
}

// Marks the targets in the range bits, on a window around the unit (reach 4 fits). Returns how many.
// A unit with reach over 1 can not move and attack in the same turn.
static uint8_t markTargets() {
  AWUnit &u = selected();
  rangeC = int8_t(u.c) - RangeHalf;
  rangeR = int8_t(u.r) - RangeHalf;
  memset(rangeBits, 0, sizeof(rangeBits));
  uint8_t c = u.c, r = u.r;
  if (unitReach(u.kind()) > 1 && (c != startC || r != startR)) return 0;
  uint8_t n = 0;
  for (uint8_t i = 0; i < enemyCount(); i++) {
    if (!isTarget(i)) continue;
    AWUnit &e = enemy(i);
    uint16_t t = uint8_t(e.r - rangeR) * RangeSize + uint8_t(e.c - rangeC);
    setBit(rangeBits, t);
    n++;
  }
  return n;
}

// The path to a reached tile (c, r), walked back along "came from".
static void tracePath(uint8_t c, uint8_t r) {
  int n = MaxPath;
  while (c != startC || r != startR) {
    uint16_t i = uint8_t(r - rangeR) * RangeSize + uint8_t(c - rangeC);
    uint8_t d = rangeFrom[i / 4];
    for (int s = i & 3; s; s--) d >>= 2;
    d &= 3;
    pathDir[--n] = d;
    c -= dirCR[d][0];
    r -= dirCR[d][1];
  }
  pathLength = MaxPath - n;
  memmove(pathDir, pathDir + n, pathLength);
}

// The arrow to tile (c, r). None when the unit can not stop there.
static void buildPath(uint8_t c, uint8_t r) {
  arrowOn = false;
  if (!canStop(c, r) || (c == startC && r == startR)) return;
  tracePath(c, r);
  arrowOn = true;
}

// ---- Drawing, in the clip rectangle ----

// Fills tiles: the move range or the fog. Both are a set of ground diamonds.
// The range: reached ground gets a light gray checker (every other white pixel turns light gray), and a black outline
// with marching dashes runs around the whole area.
// The fog: every fogged tile on the map gets the fog's checker (Fog.h), no outline.
// The range takes the pixels between the fog's, so it still shows on fogged ground. The checkers stick to the map.
static bool inTiles(int8_t c, int8_t r, bool fog) { return fog ? uint8_t(c) < mapW && uint8_t(r) < mapH && isFog(c, r) : inRange(c, r); }
static void dot(int x, int y, uint8_t color) {   // a pixel of the outline
  if (x >= clipX0 && x < clipX1) span(y, x, x + 1, 0, color * 0x11111111u);
}
// Ground first, then the outline over all of it: `ground` picks which.
static void drawTiles(uint8_t phase, bool fog, bool ground) {
  int sLo = max((camY + clipY0 - 40) / 12, 0), sHi = min((camY + clipY1 - 16) / 12, mapW + mapH - 2);
  uint32_t keep[2];   // for even and odd rows on screen: 8 pixels, the first one is even
  for (uint8_t i = 0; i < 2; i++) {
    bool odd = (i + camX + camY) & 1;
    uint32_t a = fog ? 0x77777777u : 0xFFFFFFFFu, b = 0x77777777u;   // a: pixels where x + y on the map is even. The fog darkens all, the range every other one
    if (odd) { uint32_t s = a; a = b; b = s; }
    keep[i] = (a & 0x0F0F0F0Fu) | (b & 0xF0F0F0F0u);
  }
  for (int s = sLo; s <= sHi; s++) {
    int middle = s * 12 + 28 - camY;
    for (int8_t c = max(s - mapH + 1, 0); c <= min(s, mapW - 1); c++) {
      int r = s - c;
      int x = tileX(c, r) - camX;
      if (x >= clipX1 || x + 48 <= clipX0 || !inTiles(c, r, fog)) continue;
      if (middle - 12 >= clipY1 || middle + 12 < clipY0) continue;
      if (ground) for (int dy = max(-12, clipY0 - middle), last = min(12, clipY1 - 1 - middle); dy <= last; dy++) {
        int d = dy < 0 ? -dy : dy;
        int y = middle + dy;
        span(y, x + (d ? 2 * d - 1 : 0), x + min(49 - 2 * d, 48), keep[y & 1], 0);
      }
      if (ground) continue;
      // The outline: 2 rows along each side whose neighbor is not in the range.
      bool side[4] = { !inTiles(c - 1, r, false), !inTiles(c, r - 1, false), !inTiles(c, r + 1, false), !inTiles(c + 1, r, false) };   // up left, up right, down left, down right
      if (!(side[0] | side[1] | side[2] | side[3])) continue;
      for (int k = max(0, clipX0 - x), end = min(48, clipX1 - x); k < end; k++) {
        uint8_t color = uint8_t(x + k + camX + phase) & 4 ? White : Black;   // 2 colors: marching never uncovers the map
        bool right = k >= 24;
        uint8_t half = right ? (48 - k) >> 1 : (k + 1) >> 1;
        if (side[right]) { dot(x + k, middle - half, color); dot(x + k, middle - half + 1, color); }
        if (side[2 + right]) { dot(x + k, middle + half, color); dot(x + k, middle + half - 1, color); }
      }
    }
  }
}

// The arrow: one tile picture per step of the path, in path order, later tiles over earlier ones.
// Tiles from Assets/Gamesprites/map/arrow_48x24.png (tools/arrowart.py): starts 0-3 by direction, straights
// 4-5 by axis, corners 6-9 by the two neighbors they join, heads 10-13 by direction.
// With `load` it draws nothing: it loads the tiles in that rectangle of the map picture, false when the card reads ran out.
static __attribute__((noinline)) bool drawArrow(const AWRect *load) {
  uint8_t c = startC, r = startR, from = 0;
  for (int i = 0; i <= pathLength; i++) {
    int d = i < pathLength ? pathDir[i] : from, tile;
    if (i == 0) tile = d;
    else if (i == pathLength) tile = 10 + d;
    else if (d == from) tile = 4 + (d & 1);
    else {
      int back = from ^ 2;   // the neighbors it joins are next to each other: the lower one names the corner
      tile = 6 + (((back + 1) & 3) == d ? back : d);
    }
    int x = tileX(c, r) - camX, y = tileY(c, r) + 16 - camY;
    if (load) {
      const AWPicture &p = pictures[PicArrow + tile];
      if (x + camX < load->x1 && x + camX + 48 > load->x0 && y + camY < load->y1 && y + camY + 24 > load->y0)
        for (int k = 0; k < p.count; k++) {
          if (noRead(p.first + k, ReadyLimit)) return false;
          cached(p.first + k);
        }
    } else if (x < clipX1 && x + 48 > clipX0 && y < clipY1 && y + 24 > clipY0) drawPicture(PicArrow + tile, x, y);
    c += dirCR[d][0];
    r += dirCR[d][1];
    from = d;
  }
  return true;
}

// ---- Sight, from Arduwars 1.1 ----
// Each unit sees its sight in grid steps, 1 farther on a mountain or a building. Mountains, hills and
// enemy units block the view, the view goes through at most 2 forests. The tiles that block are seen.
// Own buildings see 2 steps through everything.

// A unit on a mountain or a building sees 1 farther. Kept in the unit, set where it stops.
static void setHigh(AWUnit &u) { u.high = terrainAt(u.c, u.r) == 2 || buildingAt(u.c, u.r) != 255; }

static int sightOf(const AWUnit &u) { return unitSight[u.kind()] + u.high; }

static void setFog(uint8_t c, uint8_t r, bool fog) {
  if (fog == bitAt(fogBits, r * 32 + c)) return;
  fogChanged = true;
  if (fog) setBit(fogBits, r * 32 + c);
  else clearBit(fogBits, r * 32 + c);
}

// Background fog work (see refog), and the AI's work (AI.h): never at the same time, so they share their bytes.
// computeFog clears the fog's part after an AI turn.
constexpr uint8_t FogRadius = 7, FogBox = 2 * FogRadius + 1, FogPerLayer = 4;
static union {
  struct { uint8_t c[2], r[2], jobs, next, row; } fog;   // next, row: column and row in the box
  struct {
    uint8_t goalC, goalR, goalB;   // the goal of the unit that thinks: a tile, and its building or 255
    int16_t best;                  // the best tile so far while scoring: its score, place, the enemy to attack
    uint8_t bestC, bestR, target;
  } ai;
} work;

// The line from (c0, r0) to (c, r) on the grid (Bresenham), checked between the two ends.
// The other side's units block it, terrain is read from the SD card.
static bool lineOfSight(int c0, int r0, int c, int r, uint8_t side) {
  int dx = c - c0, sx = 1, dy = r - r0, sy = 1;
  if (dx < 0) { dx = -dx; sx = -1; }
  if (dy < 0) { dy = -dy; sy = -1; }
  dy = -dy;
  int err = dx + dy;
  int forests = 0;
  while (true) {
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; c0 += sx; }
    if (e2 <= dx) { err += dx; r0 += sy; }
    if (c0 == c && r0 == r) return true;
    uint8_t g = terrainAt(c0, r0);
    if (g == 2 || g == 6 || unitAt(side ^ 1, c0, r0) != 255) return false;
    if (g == 1 && ++forests == 3) return false;
  }
}

// A side sees tile (c, r): one of its units has it in sight on a free line, or one of its buildings is
// at most 2 steps away (through everything).
// A unit on its side's own lab: that side sees the whole map (bit side of fullView). labCheck sets it again.
uint8_t fullView;
static void labCheck() {
  fullView = 0;
  for (int i = 0; i < buildingCount; i++) {
    uint8_t o = ownerOf(i);
    readBuilding(i);
    if (bldKind == Lab && o && unitAt(o - 1, bldC, bldR) != 255) fullView |= o;
  }
}

static __attribute__((noinline)) void fogReady() { fogDone = fogChanged; fogChanged = false; }   // a piece of fog work is through

static bool seenBy(uint8_t side, int c, int r) {
  int me = side + 1;
  const int s = leads.signal[side ^ 1] & SignalLost;   // the one that signaled is seen
  if (s && s < SignalLost && unitOf(side ^ 1, s - 1).c == c && unitOf(side ^ 1, s - 1).r == r) return true;
  const bool blind = side == match.side && skillOn(side ^ 1) == Sable;   // GRAY FOG: 1 tile far
  if (fullView & me && !blind) return true;
  for (int i = 0; i < match.unitCount[side]; i++) {
    AWUnit &u = unitOf(side, i);
    uint8_t d = dist(u.c, u.r, c, r);
    if (d <= (blind ? 1 : sightOf(u)) && (!d || lineOfSight(u.c, u.r, c, r, side))) return true;
  }
  for (uint8_t i = 0; i < buildingCount; i++) {
    if (ownerOf(i) != me) continue;
    readBuilding(i);
    if (dist(bldC, bldR, c, r) <= 2 - blind) return true;
  }
  return false;
}

// The fog of the shown side (viewer), every tile. Slow (about 0.1 s on 32x32): only on a black screen.
// fogSweep works the whole map's fog out again, `tiles` at a time, row by row. Start it with fogSweepStart.
// In 1 PLAYER your turn starts on the map: the sweep runs under the YOUR TURN box (dialog in Turn.h, FogPerBox
// tiles a picture) and goes on behind the free map (loop, FogPerLayer), so no picture comes late. Until it is
// through (0.6 s on 16x16, 2.6 s on 32x32) the fog is the one of your last turn.
constexpr uint8_t FogPerBox = 2;
bool fogSweeping;
uint8_t sweepC, sweepR;
static void fogSweepStart() {
  work.fog.jobs = work.fog.next = work.fog.row = sweepC = sweepR = 0;
  fogSweeping = true;
}
static void fogSweep(int tiles) {
  for (; tiles; tiles--) {
    if (sweepR == mapH) { fogSweeping = false; fogReady(); return; }
    setFog(sweepC, sweepR, !seenBy(viewer, sweepC, sweepR));
    if (++sweepC == mapW) { sweepC = 0; sweepR++; }
  }
}
static void computeFog() {
  fogSweepStart();
  while (fogSweeping) fogSweep(255);
  mapChanged = true;
}

// After a change (a walk, a lost unit, a capture) the tiles around up to 2 places are checked again in the
// background, a few each picture on the free map (fogStep from loop), so no picture comes late. While a box is
// open the fog waits. In the AI's turn the human's fog stays as it was: startTurn works it out again on black.

static void fogStep(int tiles) {
  while (work.fog.jobs && tiles) {
    int8_t dc = work.fog.next - FogRadius, dr = work.fog.row - FogRadius;
    uint8_t c = work.fog.c[0] + dc, r = work.fog.r[0] + dr;
    if (dist(work.fog.next, work.fog.row, FogRadius, FogRadius) <= FogRadius && c < mapW && r < mapH) {
      setFog(c, r, !seenBy(viewer, c, r));
      tiles--;
    }
    if (++work.fog.next < FogBox) continue;
    work.fog.next = 0;
    if (++work.fog.row < FogBox) continue;
    work.fog.row = 0;
    work.fog.c[0] = work.fog.c[1];
    work.fog.r[0] = work.fog.r[1];
    if (!--work.fog.jobs) fogReady();
  }
}

// Once per picture on the free map, after it was drawn: less while the camera moves, none when the card had much to do.
static void fogWork() {
  int tiles = !(buttonsNow & (LEFT_BUTTON | RIGHT_BUTTON | UP_BUTTON | DOWN_BUTTON)) ? 2 * FogPerLayer : pictureReads > 4 ? 0 : 2;
  if (fogSweeping) fogSweep(tiles);
  else fogStep(tiles);
}

static void refog(uint8_t c, uint8_t r) {
  uint8_t was = fullView;
  labCheck();
  if (aiTurn) return;
  if (uint8_t(was ^ fullView) & uint8_t(viewer + 1)) { fogSweepStart(); return; }   // a lab's view came or went: the whole map
  while (work.fog.jobs == 2) fogStep(1);
  work.fog.c[work.fog.jobs] = c;
  work.fog.r[work.fog.jobs++] = r;
}

// After a walk, before the fog catches up: did the walk uncover an enemy? (no Cancel then)
static bool uncovered() {
  for (int i = 0; i < enemyCount(); i++) {
    AWUnit &e = enemy(i);
    if (isFog(e.c, e.r) && seenBy(selSide, e.c, e.r)) return true;
  }
  return false;
}
