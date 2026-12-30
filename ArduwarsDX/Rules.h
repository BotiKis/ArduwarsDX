#pragma once
// Move rules on the square grid, the move range of a selected unit, the path to the cursor,
// and how the range and the movement arrow are drawn.

// Unit kinds: see Match.h. Move distance per kind, from the old game.
// Planes fly: 1 more than the old game, and the ground under them costs nothing (flood). The AIRLIFT stays at 8, the move window's limit.
const uint8_t unitMove[KindCount] = { 3, 2, 5, 3, 3,  7, 5, 7, 4, 4, 3, 3, 4,  6, 8, 5, 8,  5, 6, 6, 6 };
// The sounds of a kind (Music.h): how it moves, from SoundFoot on (foot, wheels and tracks, helicopter, plane, ship), * 16 + its weapon, from SoundGun on
// (machine gun, cannon, big gun, rocket, bomb).
const uint8_t unitSounds[KindCount] = { 0x00, 0x03, 0x00, 0x02, 0x02,  0x10, 0x14, 0x10, 0x11, 0x11, 0x12, 0x13, 0x13,  0x20, 0x30, 0x34, 0x20,  0x42, 0x42, 0x40, 0x40 };

// Terrain kinds (tools/mapconv.py): 0 Plains, 1 Forest, 2 Mountain, 3 Sea, 4 Shore, 5 Road, 6 Hill, 7 Wall: only planes cross it. A cracked wall is one until it is shot, then a forest (setCracks in MapView.h).
// In the move range 7 is a shipyard, land for land units and water for ships.
// Where each class of unit may go, one bit per terrain kind.
// ponytail: other buildings are not checked. A ship may enter a building that stands on water.
constexpr uint8_t Shipyard = 7;
// Move classes: 0 foot, 1 wheels, 2 air, 3 ship.
static __attribute__((noinline)) uint8_t moveClass(uint8_t kind) { return kind < FirstVehicle ? 0 : kind < FirstPlane ? 1 : kind < FirstShip ? 2 : 3; }
// A foot unit: SOLDIER, MECH, SPECOPS, the BULWARK and the MORTAR. They capture and ride in an ASSIST or AIRLIFT.
static bool isFoot(uint8_t kind) { return !moveClass(kind); }
const uint8_t classTerrain[4] = { 0b11100111, 0b11100011, 0b11111111, 0b10011000 };
static uint8_t terrainBits(uint8_t kind) { return classTerrain[moveClass(kind)]; }

// Price per kind in hundreds, and sight in tiles, from Arduwars 1.1.
const uint8_t unitPrice[KindCount] = { 10, 30, 60, 30, 30,  40, 50, 50, 60, 120, 60, 60, 150,  90, 150, 220, 80,  120, 180, 100, 90 };
const uint8_t unitSight[KindCount] = { 2, 1, 3, 2, 2,  4, 2, 2, 2, 2, 2, 3, 3,  4, 5, 4, 4,  4, 5, 2, 3 };

// Building i on the SD card: its tile and kind.
uint8_t bldC, bldR, bldKind;
static void readBuilding(int i) {
  const AWBld &b = mapBlds[i];
  bldC = b.c;
  bldR = b.r;
  bldKind = b.kind & 15;
}

// The HQ of the other side than `side`: its index, its tile in bldC, bldR. A story map may have none: buildingCount.
static __attribute__((noinline)) uint8_t enemyHQ(uint8_t side) {
  uint8_t hq = 0;
  do readBuilding(hq); while ((bldKind || ownerOf(hq) == uint8_t(side + 1)) && ++hq < buildingCount);
  return hq;
}

// The building on tile (c, r): its index, 255 for none. bldKind gets its kind.
static uint8_t buildingAt(uint8_t c, uint8_t r) {
  int i = bldAt(c, r);
  if (i != 255) bldKind = mapBlds[i].kind & 15;
  return i;
}

// ---- Combat, numbers from the old game ----

// Per kind: attack (its damage before attackTable and defense), reach (attack range in grid steps),
// defense (each point takes 10% off a hit).
const uint8_t unitStats[KindCount][3] = {
  {2,1,1}, {4,1,1}, {6,1,1}, {2,1,4}, {2,4,0},
  {4,1,2}, {5,1,3}, {1,1,2}, {6,1,3}, {9,1,5}, {4,3,2}, {4,4,2}, {5,4,2},
  {4,1,0}, {6,1,1}, {9,1,1}, {0,0,2},
  {6,1,2}, {7,3,3}, {0,0,4}, {3,1,1},
};
static __attribute__((noinline)) uint8_t unitStat(uint8_t kind, uint8_t i) { return unitStats[kind][i]; }
static uint8_t unitReach(uint8_t kind) { return unitStat(kind, 1); }
static bool staysToShoot(uint8_t kind) { return unitReach(kind) > 1 && kind != Mortar; }   // a gun can not move and attack in the same turn, the MORTAR can
static uint8_t strikeSteps(uint8_t kind) { return unitReach(kind) + (staysToShoot(kind) ? 0 : unitMove[kind]); }   // how far it hits in one turn, as the crow flies

// How hard each kind hits each other kind, in quarters of its own attack: 4 as its attack says, 6 is 1.5 times, 0 can not attack it.
// A row per attacker, a column per defender, both in the order of the kinds (no column for the MORTAR). ROW packs two numbers into a byte (15 at most).
// Planned in groups (user, 2026-12-25), then changed per unit. Change it with the workspace's tools/balance/web.py.
#define ROW(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t) { a << 4 | b, c << 4 | d, e << 4 | f, g << 4 | h, i << 4 | j, k << 4 | l, m << 4 | n, o << 4 | p, q << 4 | r, s << 4 | t }
const uint8_t attackTable[KindCount][10] = {
  ROW(6, 6, 6, 6, 4, 4, 4, 4, 4, 6, 6, 6, 4, 0, 0, 4, 2, 2, 2, 4),   // SOLDIER
  ROW(4, 4, 4, 10, 6, 6, 6, 7, 8, 6, 6, 6, 4, 0, 0, 4, 2, 2, 2, 4),   // MECH
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 6, 6, 6, 2, 0, 0, 4, 2, 2, 2, 2),   // SPECOPS
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 6, 6, 6, 4, 0, 0, 4, 2, 2, 2, 4),   // BULWARK
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 0, 0, 0, 0, 4, 4, 4, 4),   // MORTAR. It has no column: it is hit like a SOLDIER (damage)
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 2, 0, 0, 4, 2, 4, 4, 2),   // SCOUT
  ROW(3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 0, 0, 0, 0, 2, 2, 2, 2),   // RAM
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 0, 0, 4, 4, 4, 4, 4),   // ASSIST
  ROW(4, 4, 4, 4, 5, 4, 4, 4, 4, 6, 6, 6, 2, 0, 0, 4, 3, 4, 4, 2),   // TANK
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 3, 0, 0, 4, 4, 4, 4, 4),   // BIGTANK
  ROW(3, 3, 3, 4, 4, 4, 4, 3, 4, 4, 4, 4, 3, 0, 0, 4, 4, 4, 4, 4),   // ARTILLERY
  ROW(3, 3, 3, 4, 4, 4, 4, 3, 4, 4, 4, 4, 6, 6, 6, 6, 5, 5, 5, 4),   // ROCKET
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 4, 4, 5, 6, 4),   // MISSILES
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 6, 6, 6, 4, 2, 3, 4, 4, 4, 4, 4),   // HELI
  ROW(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 5, 5, 4, 0, 0, 0, 0),   // FIGHTER
  ROW(4, 4, 4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 1, 1, 1, 2, 4, 5, 6, 4),   // BOMBER
  ROW(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),   // AIRLIFT
  ROW(3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 0, 0, 4, 5, 5, 5, 5),   // CRUISER
  ROW(3, 3, 3, 3, 3, 3, 3, 3, 4, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4),   // BATTLESHIP
  ROW(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),   // LANDER
  ROW(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 0, 0, 4, 6, 6, 6, 6),   // GUNBOAT
};

constexpr uint8_t FullHealth = 10;
// How much of its attack a unit keeps at 0 to 10 health, in %. It drops late and then fast, never below half (user, 2026-12-27).
const uint8_t healthPart[FullHealth + 1] = { 0, 54, 67, 76, 83, 88, 92, 95, 97, 99, 100 };
constexpr uint8_t FortifyBonus = 1;   // extra defense behind sandbags, the same as a hill

// The terrain kind of tile (c, r).
static uint8_t terrainAt(int c, int r) {
  return gridAt(c, r) & 7;   // 8: a bridge (liftAt)
}

// Cover on tile (c, r) for ground units and ships: HQ and mountain 2, other buildings, hill and forest 1.
static uint8_t coverAt(uint8_t c, uint8_t r) {
  if (buildingAt(c, r) != 255) return bldKind ? 1 : 2;
  return 0x1000210 >> terrainAt(c, r) * 4 & 3;
}

static bool noCover(int kind) { return kind >= FirstPlane && kind < FirstShip; }
static int coverOf(const AWUnit &u) { return noCover(u.kind()) ? 0 : coverAt(u.c, u.r) + (u.fortified ? FortifyBonus : 0); }

// The planned damage of `a` on `d`: attack times attackTable (rounded down), scaled by healthPart (rounded up), less 10% per point of defense
// and 5% per point of cover and Fortify (to the nearest), at least 1. Of the cover only what `d` has more than `a` counts (user, 2026-12-27).
// 0 when `a` can not hit `d`. Planes get no cover.
// The skill of the side whose turn it is counts for its attacks, not for the hit back (back): Mira hits as if at full health, Orm leaves
// 1 of the cover and hits 1 harder, Branka hits 2 harder on 8 or more health.
static uint8_t damage(const AWUnit &a, const AWUnit &d, bool back = false) {
  int ak = a.kind(), dk = d.kind(), col = dk < Mortar ? dk : dk == Mortar ? 0 : dk - 1;   // the MORTAR has no column: it is hit like a SOLDIER
  const int part = attackTable[ak][col >> 1] >> (col & 1 ? 0 : 4) & 15;
  if (!part) return 0;
  const int skill = back ? 0 : skillOn(match.side);
  int num = (unitStat(ak, 0) * part >> 2) * healthPart[skill == Mira ? FullHealth : a.health] + 99, hit = num / 100;
  int cover = 0;
  if (!noCover(dk)) cover = -coverOf(a), cover = max(cover + coverOf(d), 0);
  if (skill == Orm && cover > 1) cover = 1;
  if (ak != Ram) hit = max(hit - (hit * (unitStat(dk, 2) * 2 + cover) + 10) / 20, 1);   // no armor or cover helps against the RAM
  if (skill == Orm) hit++;
  if (skill == Branka && d.health > 7) hit += 2;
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
static int leftAfter(uint8_t terrain, uint8_t left) {
  if (terrain == Dock) return 0;
  if (terrain == 2 && left > 2) left = 2;
  uint8_t cost = 1 + (terrain == 1 || terrain == 6);
  return left > cost ? left - cost : 0;
}

// The range lives in a window around the unit, big enough for the longest move (7, plus 1 on a road).
constexpr uint8_t RangeSize = 17, RangeHalf = 8;
constexpr uint16_t RangeTiles = RangeSize * RangeSize;
uint8_t way[RangeTiles];         // per tile of the window: the ground in the low 4 bits (15: no way), the moves left + 1 in the high ones, 0 not reached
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

static int wayAt(int c, int r) { return unsigned(c - rangeC) < RangeSize && unsigned(r - rangeR) < RangeSize ? (r - rangeR) * RangeSize + c - rangeC : -1; }
static __attribute__((noinline)) bool inRange(uint8_t c, uint8_t r) { int i = wayAt(c, r); return i >= 0 && way[i] >> 4; }
// The strike zone: the range shown is an enemy's. The tiles it can hit in its next turn: around each tile it reaches, a gun (staysToShoot) around where it stands.
static bool zoneOn() { return rangeOn && selSide != match.side; }
static __attribute__((noinline)) bool inZone(int c, int r) {
  const AWUnit &u = selected();
  const int reach = unitReach(u.kind());
  if (staysToShoot(u.kind())) return abs(c - u.c) + abs(r - u.r) <= reach;
  for (int y = -reach; y <= reach; y++) for (int x = abs(y) - reach; x <= reach - abs(y); x++) if (inRange(c + x, r + y)) return true;
  return false;
}

// The unit of a side on a grid tile: its index, 255 for none.
static __attribute__((noinline)) uint8_t unitAt(uint8_t side, uint8_t c, uint8_t r) { return findUnit(side, c, r, 0); }

// Who stands on a grid tile: 0 nobody, 1 player 1, 2 player 2.
static uint8_t unitOn(uint8_t c, uint8_t r) {
  return unitAt(0, c, r) != 255 ? 1 : unitAt(1, c, r) != 255 ? 2 : 0;
}

// Building b belongs to the selected unit's side.
static __attribute__((noinline)) bool mine(uint8_t b) { return ownerOf(b) == selSide + 1; }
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

// The selected unit may board own unit i: a foot unit into an empty ASSIST or AIRLIFT, a land unit into a
// LANDER with room (it takes 2). A loaded ASSIST boards nothing.
static bool canBoard(uint8_t i) {
  AWUnit &u = selected(), &o = unitOf(selSide, i);
  uint8_t k = o.kind(), uk = u.kind();
  if (!capacity(k) || i == selUnit || inside(selSide, i)) return false;
  uint8_t limit = k == Lander ? FirstPlane : FirstVehicle;   // of the carriers only the ASSIST is under it
  if (uk >= limit || (uk == Assist && loadOf(selSide, u.c, u.r))) return false;
  uint8_t first = cargoAt(selSide, o.c, o.r, 0);
  return first == 255 || (k == Lander && cargoAt(selSide, o.c, o.r, first + 1) == 255);
}

// Terrain, units and buildings of the window, as the selected unit's side knows them.
static void fillWindow() {
  const AWUnit &u = selected();
  for (int i = 0; i < RangeTiles; i++) {
    const int c = rangeC + i % RangeSize, r = rangeR + i / RangeSize;
    int g = unsigned(c) < mapW && unsigned(r) < mapH ? terrainAt(c, r) : 15;
    if (g == 7) g = isPlane(u.kind()) ? 0 : 15;   // a wall
    else if (g < 8 && buildingAt(c, r) != 255 && bldKind == 4) g = Shipyard;
    if (g < 8) g = terrainBits(u.kind()) >> g & 1 ? isPlane(u.kind()) ? 0 : g : 15;
    way[i] = g;
  }
  for (uint8_t side = 0; side < 2; side++)   // enemies hidden in the fog do not block, running into one is an ambush
    for (int i = 0; i < match.unitCount[side]; i++) {
      AWUnit &o = unitOf(side, i);
      const int t = wayAt(o.c, o.r);
      if (t >= 0 && (side == selSide ? canBoard(i) && (side == match.side || !isFog(o.c, o.r)) : !hidden(i))) way[t] = side == selSide ? Dock : 15;
    }
}

// Floods `moves` from the window's center (fillWindow first). Tiles are taken in order of most moves left, so each tile spreads once.
static void flood(int moves) {
  way[RangeTiles / 2] = (way[RangeTiles / 2] & 15) | moves << 4;
  for (int m = moves; m > 0; m--)
    for (int i = 0; i < RangeTiles; i++) {
      if (way[i] >> 4 != m) continue;
      const int l = leftAfter(way[i] & 15, m);
      for (int d = 0; d < 4; d++) {
        const int n = wayAt(rangeC + i % RangeSize + dirCR[d][0], rangeR + i / RangeSize + dirCR[d][1]);
        if (n >= 0 && (way[n] & 15) <= Dock && l > way[n] >> 4) way[n] = (way[n] & 15) | l << 4;
      }
    }
}

// The move range of the selected unit, into way.
static void floodRange() {
  AWUnit &u = selected();
  startC = u.c;
  startR = u.r;
  rangeC = int8_t(u.c) - RangeHalf;
  rangeR = int8_t(u.r) - RangeHalf;
  fillWindow();
  int moves = unitMove[u.kind()] + 1;
  const bool fast = skillOn(match.side) == Wicket && selSide == match.side;   // ZOOMIES: twice as far, 8 tiles at most, the window's limit
  if (fast) moves += moves - 1;
  if (way[RangeTiles / 2] == 5) moves++;   // starting on a road gives one more, not to a plane
  if (fast) moves = min(moves, RangeHalf + 1);
  if (unloading) { moves = 2; way[RangeTiles / 2] = 0; }   // out of a carrier: one step onto any tile it can stand on
  // Own units inside the range stay inside the outline, but the unit can not stop on them (canStop).
  flood(moves);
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

// The planned hit back of `d`, hit by `a`, with the health it has left. 0: destroyed, too far away or it can not hit `a`.
static uint8_t hitBack(const AWUnit &d, const AWUnit &a) {
  return d.health && distance(a, d) == 1 && unitReach(a.kind()) == 1 && unitReach(d.kind()) == 1 ? damage(d, a, true) : 0;
}

// Cracked wall i can be shot by the selected unit from (c, r): it stands, is in reach, and the unit has a heavy weapon (user, 2026-12-28).
constexpr uint32_t Heavy = 1 << 1 | 1 << Mortar | 1 << Ram | 1 << 8 | 1 << 9 | 1 << 10 | 1 << 11 | 1 << 15 | 1 << 17 | 1 << 18 | 1 << 20;   // MECH, MORTAR, RAM, both tanks, ARTILLERY, ROCKET, BOMBER, the ships that shoot
static __attribute__((noinline)) bool canBreak(int i) {
  const AWUnit &u = selected();
  const uint8_t *p = crackAt(i);
  return Heavy >> u.kind() & 1 && !(kept.broken >> i & 1) && dist(u.c, u.r, p[0], p[1] & 31) <= unitReach(u.kind());
}

// The selected unit has a target: 1 an enemy, 2 only a cracked wall.
static int hasTarget() {
  AWUnit &u = selected();
  if (staysToShoot(u.kind()) && (u.c != startC || u.r != startR)) return 0;
  for (int i = 0; i < enemyCount(); i++) if (isTarget(i)) return 1;
  for (int i = 0; i < mapHdr.cracks; i++) if (canBreak(i)) return 2;
  return 0;
}

// The path to a reached tile (c, r), walked back.
static void tracePath(uint8_t c, uint8_t r) {
  int n = MaxPath;
  while (c != startC || r != startR) {   // back to the tile this one was reached from first: the most moves left, then the first in the window
    int best = 0, dir = 0;
    for (int k = 0; k < 4; k++) {
      const int d = k < 2 ? 1 - k : k, from = wayAt(c - dirCR[d][0], r - dirCR[d][1]), m = from < 0 ? 0 : way[from] >> 4;
      if (m > best && leftAfter(way[from] & 15, m) == way[wayAt(c, r)] >> 4) { best = m; dir = d; }
    }
    pathDir[--n] = dir;
    c -= dirCR[dir][0];
    r -= dirCR[dir][1];
  }
  pathLength = MaxPath - n;
  for (int i = 0; n < MaxPath;) pathDir[i++] = pathDir[n++];
}

// The arrow to tile (c, r). None when the unit can not stop there.
static void buildPath(uint8_t c, uint8_t r) {
  arrowOn = false;
  if (!canStop(c, r) || (c == startC && r == startR)) return;
  tracePath(c, r);
  arrowOn = true;
}

// ---- The arrow ----

// One tile picture per step of the path, in path order, later tiles over earlier ones: f(tile picture, c, r) for each.
// Tiles from Assets/Gamesprites/map/arrow_48x24.png (tools/arrowart.py): starts 0-3 by direction, straights
// 4-5 by axis, corners 6-9 by the two neighbors they join, heads 10-13 by direction.
bool arrowNew;   // the path changed since its pieces came into RAM
template <class F> static void arrowSteps(F f) {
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
    f(tile, c, r);
    c += dirCR[d][0];
    r += dirCR[d][1];
    from = d;
  }
}
static int arrowPack(uint8_t *to) {   // the pieces this path needs, two halves a tile, into the cache: where each one lies, then the pieces
  uint32_t need = 0;
  arrowSteps([&](int tile, int, int) { need |= 3 << tile * 2; });
  uint16_t at[ArrowParts + 1];
  memcpy(at, cardBlock(StripBlock + ArrowBlocks), sizeof at);
  int n = 2 * ArrowParts;
  for (int k = 0; k < int(ArrowParts); k++) if (need >> k & 1) {
#ifdef CHSIM
    if (n + at[k + 1] - at[k] > int(ArrowRoom)) { fprintf(stderr, "wrong: the arrow has no room\n"); exit(1); }   // else its tip shows what lies behind it: units and other pictures
#endif
    ((uint16_t *)to)[k] = n;
    for (int j = at[k]; j < at[k + 1]; j++) to[n++] = cardBlock(StripBlock + ArrowBlocks + j / 512)[j % 512];
  }
  return n;
}
static void drawArrow() {   // over the cursor, under the units
  if (arrowNew) { const int s = findSlot(ArrowTag); if (s != NoSlot) dropSlot(s); }
  arrowNew = false;
  arrowSteps([](int tile, int c, int r) { for (int i = 0; i < 2; i++) addThing(0, ArrowTag, tileX(c, r), tileY(c, r) + 16, 99, 0, tile * 2 + i); });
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
    int best;                      // the best tile so far while scoring: its score, place, the enemy to attack
    uint8_t bestC, bestR, target;
    uint16_t cracks;               // the cracked walls it wants to break, a bit each (aiWalls)
    uint8_t deep;                  // for routeAt: how it counts broken walls for this unit (aiWalls)
    uint8_t wall;                  // the one it breaks from the best tile, 255 none
  } ai;
} work;

// The line from (c0, r0) to (c, r) on the grid (Bresenham), checked between the two ends.
// The other side's units block it, terrain is read from the SD card.
static bool lineOfSight(int c0, int r0, int c, int r, int side) {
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
    if (g == 2 || g > 5 || unitAt(side ^ 1, c0, r0) != 255) return false;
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


static bool seenBy(uint8_t side, int c, int r) {
  int me = side + 1;
  if (leads.signal[side ^ 1] & SignalGiven) for (int i = 0; i < match.unitCount[side ^ 1]; i++) { const AWUnit &u = unitOf(side ^ 1, i); if (u.signaled && u.c == c && u.r == r) return true; }   // the ones that signaled are seen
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
    if (sweepR == mapH) { fogSweeping = false; cardHit = true; return; }   // under a band the map stands still until here
    setFog(sweepC, sweepR, !seenBy(viewer, sweepC, sweepR));
    if (++sweepC == mapW) { sweepC = 0; sweepR++; }
  }
}
static void computeFog() {
  fogSweepStart();
  while (fogSweeping) fogSweep(255);
  barDrawn = false;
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
    work.fog.jobs--;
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
