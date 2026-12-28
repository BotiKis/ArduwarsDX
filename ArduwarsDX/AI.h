#pragma once
// The enemy AI of 1 PLAYER, from Arduwars 1.1 (AWGameAI.cpp): the same scoring, the code rewritten around it.
//
// The AI is simple and greedy. Every unit looks at all tiles it can reach this turn and takes the one with
// the best score: attacking for the most damage, capturing (the enemy HQ most of all), or getting closer to
// its goal along a real route, with cover as a small plus. Then it buys at every free shipyard, airport and
// workshop it owns: units that can fight on land, or that can hit an enemy unit it saw.
//
// It plays fair: it only knows the enemy units its own units and buildings see (AWUnit::seen, aiLook).
// When it sees none near, it marches on the enemy HQ. It defends its buildings: an enemy unit on one is its
// first target, on the HQ most of all, and units up to 2 turns away come back for it.
//
// Routes: the goal is an enemy unit, a building, or the unit's own tile. Routes to buildings come from the
// SD card (one route map per building and move class, tools/mapconv.py), and so do routes to an enemy unit
// on a building. Other enemy units are approached by straight distance (no room for a route flood).
//
// Thinking runs in pieces with a picture drawn between them (mapPicture in Turn.h). The walk, fights and captures are the ones of a human turn.

constexpr uint8_t FarAway = 127;

// How well it thinks: a number per skill (tools/ai in the workspace finds them), all 0 plays as Arduwars 1.1. Money, dice and sight never differ.
enum Dial : uint8_t {
  DOn,      // 1: the skills below count
  DWorth,   // an attack counts the cash it destroys (16ths)
  DBack,    // less the cash the hit back costs (16ths)
  DKill,    // more for a unit destroyed (16ths of its price for full health)
  DEager,   // any attack, 8 each
  DDanger,  // less for a tile where the enemies it knows can hit it next turn (16ths of the cash)
  DTeam,    // each own unit within 3 tiles makes that danger count less (8ths)
  DHealAt,  // with this health or less it goes back to a building that heals
  DHeal,    // standing on such a building (16ths of the cash that heals)
  DOrder,   // 1: guns and the RAM attack first, then the others that can, then the rest moves
  DClaim,   // steps a building counts farther when another unit goes there already
  DBuyBack, // buying: less for what the enemies it knows do to the new unit (16ths)
  DBuyCost, // buying: low buys for the best price, high the strongest unit (units of 1000)
  DFoot,    // buying: foot units at most (16ths of the army)
  DGrab,    // buying: Soldiers first while there are fewer foot units than this part (16ths) of the buildings that are not its own
  DPush,    // a step closer to the goal (4 in Arduwars 1.1)
  DGun,     // buying: more for units that shoot far (16ths)
  DFleet,   // buying: that many ships and that many planes at most (5 in Arduwars 1.1)
  DBold,    // a big army minds danger less (16ths off with a full one)
  DUlt,     // the ultimate waits until it brings this much cash (320 each). Not SABLE's and NIL + NOLL's: they come at the end of the turn
  DSlip,    // chance on top of every tile's score: with more it often takes a move that is only nearly the best
  DialCount
};
#ifdef AWDIALS
static uint8_t dials[2][DialCount];   // the test tool sets them per side
static int mind(Dial d) { return dials[selSide][DOn] ? dials[selSide][d] : 0; }
#else
static constexpr uint8_t dials[4][DialCount] = {   // a row for each aiLevel: the user's levels, in the order of the enum (tools/ai/play.py --dials)
  { 1, 1, 1, 0, 3, 0, 7, 0, 2, 0, 3, 0, 31, 15, 1, 5, 3, 6, 16, 0, 32 },   // Easy, 10%
  { 1, 3, 4, 0, 3, 2, 7, 1, 10, 0, 13, 0, 31, 12, 2, 5, 3, 6, 16, 1, 14 },   // Normal, 40%
  { 1, 6, 8, 0, 3, 3, 7, 2, 20, 1, 26, 0, 31, 9, 5, 5, 3, 6, 16, 2, 2 },   // Hard, 80%
  { 1, 5, 6, 0, 3, 2, 7, 2, 15, 1, 19, 0, 31, 11, 4, 5, 3, 6, 16, 2, 6 },   // Normal in Iron Shore, 60%: with 40% it was too easy (the user, 2026-12-28)
};
static __attribute__((noinline)) int mind(Dial d) { return dials[aiLevel == 1 && match.mission == 14 ? 3 : aiLevel][d]; }
#endif

// The AI's view: marks the enemy units it sees now. Seen stays seen for the rest of its turn.
static void aiLook() {
  labCheck();
  for (int i = 0; i < enemyCount(); i++) { AWUnit &e = enemy(i); e.seen |= seenBy(selSide, e.c, e.r); }
}

// Closeness of tile (c, r) to building b for a unit of `kind`, from the route maps. Move classes: foot, wheels, air, ship.
// Closeness on the goal itself, 127 - route length elsewhere, 0 no way.
// The maps have the cracked walls whole. Each of them has route maps of its own, for foot and wheels, behind those of the buildings: over a broken one the way is
// the way from the building to it and from it on. deep: how many broken walls behind each other count.
static __attribute__((noinline)) uint8_t routeAt(uint8_t c, uint8_t r, uint8_t kind, uint8_t b, int deep = 2) {
  const int cls = moveClass(kind), tile = r * mapW + c, size = mapW * mapH;
  int best = cardPeek(mapRoutes + (cls * buildingCount + b) * size + tile);
  if (cls < 2 && deep) for (int i = 0; i < mapHdr.cracks; i++) {
    if (!(kept.broken >> i & 1)) continue;
    const int on = cardPeek(mapRoutes + (4 * buildingCount + cls * mapHdr.cracks + i) * size + tile);
    if (on <= best) continue;   // no way over it is shorter
    const int to = routeAt(crackAt(i)[0], crackAt(i)[1] & 31, kind, b, deep - 1);
    if (to) best = max(best, on + to - FarAway);
  }
  return best;
}

// How close tile (c, r) is to the goal of the unit that thinks: by route, or straight.
static __attribute__((noinline)) int nearness(int c, int r) {
  return work.ai.goalB == 255 ? FarAway - dist(c, r, work.ai.goalC, work.ai.goalR) : routeAt(c, r, selected().kind(), work.ai.goalB, work.ai.deep);
}

// A wall stands on the straight line between two units.
static __attribute__((noinline)) bool walled(const AWUnit &a, const AWUnit &b) {
  const int dc = b.c - a.c, dr = b.r - a.r, n = max(abs(dc), abs(dr));
  for (int k = 1; k < n; k++) if (terrainAt(a.c + (2 * dc * k + n) / (2 * n), a.r + (2 * dr * k + n) / (2 * n)) == 7) return true;
  return false;
}

// A story mission with an escort: the escorted unit is player 1's first.
static bool isEscort(const AWUnit &e) { return match.goal[0] == GoalEscort && &e == match.units[0]; }

// What attacking enemy e is worth to the selected unit (0: it can not hit it): the damage, plus the target's
// missing health times 4 (a 2 HP unit +32, so the AI keeps hitting the hurt unit, also before a unit on one of
// its buildings, +20), 40 more for a unit on its HQ, 60 more for the escorted unit.
ROOM(score, aiValue) static uint8_t aiValue(AWUnit &e) {
  uint8_t v = damage(selected(), e);
  if (!v) return 0;
  if (isEscort(e)) v += 60;
  uint8_t b = buildingAt(e.c, e.r);
  if (b != 255 && mine(b)) v += bldKind ? 20 : 40;
  return v;
}

// The cash in units of 10 that a hit of `hit` on unit d destroys.
static int cash(const AWUnit &d, int hit) { return min(hit, int(d.health)) * unitPrice[d.kind()]; }

// The cash the enemies it knows can destroy next turn when unit u stands on its tile, as the crow flies. Enemy `gone` will not be there.
static __attribute__((noinline)) int dangerAt(const AWUnit &u, int gone) {
  int sum = 0;
  for (int i = 0; i < enemyCount(); i++) {
    if (hidden(i) || i == gone) continue;
    const AWUnit &e = enemy(i);
    if (distance(u, e) <= strikeSteps(e.kind()) && (isPlane(e.kind()) || unitReach(e.kind()) > 1 || !walled(u, e))) sum += damage(e, u, true);
  }
  if (!sum) return 0;
  sum = 8 * cash(u, sum);
  int friends = 0;
  if (mind(DTeam)) for (int i = 0; i < match.unitCount[selSide]; i++) {
    const AWUnit &o = unitOf(selSide, i);
    if (i != selUnit && !inside(selSide, i) && unitStat(o.kind(), 0) && distance(u, o) <= 3) friends++;
  }
  return sum / (8 + friends * mind(DTeam));
}

// Building kind b heals a unit of kind k (upkeep in Turn.h).
static bool heals(int b, int k) { return moveClass(k) < 2 ? b != 3 && b != 4 : b == (k < FirstShip ? 3 : 4); }

static uint8_t claimed[MaxBuildings / 8];   // buildings that foot units go to this turn

// The goal: the closest of the enemy units it knows, the enemy HQ, and for infantry the buildings it can
// capture. Buildings, and enemy units standing on one, by route. Other enemy units by straight distance, for land
// units and ships only within 2 turns: farther ones count less than any building. Ships also go for a shipyard that is
// not theirs, by route: in a straight line they ran into dead ends on the coast. A workshop it can take counts 12 steps closer.
// Infantry skip a building another unit of its own stands on. An enemy on one of its buildings within 2 turns gets 128 more. The escorted unit is always the goal. With no goal it scouts: straight toward the enemy HQ (every second unit: the map center).
// Ferrying: a soldier that can walk to no building it could take waits for an AIRLIFT or a LANDER (ferry) and boards one in its
// range. A loaded ferry goes to the closest building to take, next to it the soldier gets out onto it.
static uint8_t stranded;   // such soldiers: this turn in the low 4 bits, the turn before in the high ones
static uint8_t role;       // of the selected unit: 1 such a soldier, 2 a ferry with soldiers to carry, 0 all others
static __attribute__((noinline)) bool isFerry(uint8_t kind) { return kind == Airlift || kind == Lander; }
ROOM(goal, aiGoal) static void aiGoal() {
  AWUnit &u = selected();
  bool loaded = loadOf(selSide, u.c, u.r);
  bool foot = isFoot(u.kind());
  role = foot ? 1 : isFerry(u.kind()) && (loaded || stranded) ? 2 : 0;
  uint8_t near = FarAway - 2 * (unitMove[u.kind()] + 1), best = 0, enemies = enemyCount();   // near: closeness 2 turns away
  int count = enemies + buildingCount;
  work.ai.goalC = u.c;
  work.ai.goalR = u.r;
  work.ai.goalB = 255;
  for (uint8_t i = 0; i < count; i++) {
    int closeness, b, c, r;
    if (i < enemies) {
      AWUnit &e = enemy(i);
      if (role == 2) continue;
      if (hidden(i)) continue;
      c = e.c;
      r = e.r;
      b = buildingAt(c, r);
      if (b == 255) {
        closeness = FarAway - distance(u, e);
        // a land unit or ship hunts by straight distance only nearby: farther off, any building beats it (soldiers waited at the shore of a bay)
        if (!isPlane(u.kind()) && (closeness <= near || (unitReach(u.kind()) == 1 && walled(u, e)))) closeness >>= 2;   // nor one behind a wall
      } else {
        closeness = routeAt(u.c, u.r, u.kind(), b);
        if (mine(b) && closeness > near) closeness += 128;
      }
      if (mind(DOn) && !damage(u, e)) continue;   // it can not hit that one
      if (closeness && isEscort(e)) closeness = 255;   // the escort first, if it knows a way
    } else {
      // the enemy HQ, for infantry a building to take, for ships a shipyard
      b = i - enemies;
      readBuilding(b);
      c = bldC;
      r = bldR;
      uint8_t on = unitAt(selSide, c, r), e = unitAt(selSide ^ 1, c, r);
      if (role == 2) {   // loaded: a building to take. Empty: a LANDER goes home to a shipyard
        if (loaded ? mine(b) || on != 255 || (e != 255 && !hidden(e)) : !mine(b) || bldKind != 4) continue;
      } else
      if (mine(b) || (bldKind && !foot && (bldKind != 4 || moveClass(u.kind()) < 3))) continue;
      if (foot && on != 255 && on != selUnit) continue;   // another unit of its own is already taking it
      closeness = routeAt(u.c, u.r, u.kind(), b);
      if (closeness) {
        if (role == 1) role = 0;
        if (bldKind == 2) closeness += 12;   // a workshop to take counts 12 steps (4 soldier turns) closer
        if (mind(DClaim) && foot && bitAt(claimed, b)) closeness = max(closeness - mind(DClaim), 1);
      }
    }
    if (closeness > best) { best = closeness; work.ai.goalC = c; work.ai.goalR = r; work.ai.goalB = b; }
  }
  // Hurt: back to the closest free building that heals it.
  if (u.health <= mind(DHealAt)) {
    int back = 0;
    for (int b = 0; b < buildingCount; b++) {
      readBuilding(b);
      const int on = unitAt(selSide, bldC, bldR);
      if (!mine(b) || !heals(bldKind, u.kind()) || (isShop(bldKind) && moveClass(u.kind()) < 2) || (on != 255 && on != selUnit)) continue;
      const int way = routeAt(u.c, u.r, u.kind(), b);
      if (way > back) { back = way; best = way; work.ai.goalC = bldC; work.ai.goalR = bldR; work.ai.goalB = b; }
    }
  }
  if (role == 1) stranded++;
  // An empty AIRLIFT flies to the closest soldier that stands still.
  if (role == 2 && !loaded && u.kind() == Airlift) {
    uint8_t far = 255;
    work.ai.goalB = 255;
    for (uint8_t i = 0; i < match.unitCount[selSide]; i++) {
      AWUnit &o = unitOf(selSide, i);
      uint8_t d = distance(u, o);
      if (isFoot(o.kind()) && o.fortified && !inside(selSide, i) && d < far) { far = d; best = 1; work.ai.goalC = o.c; work.ai.goalR = o.r; }
    }
  }
  // Scout: no unit in sight and no route (ships, or a map with no buildings): walk straight to the enemy HQ tile, else the map center.
  if (!best) {
    work.ai.goalC = mapW / 2;
    work.ai.goalR = mapH / 2;
    if (!(selUnit & 1) && enemyHQ(selSide) < buildingCount) { work.ai.goalC = bldC; work.ai.goalR = bldR; }   // every second unit: the center
  }
}

// The cracked walls the unit can come to this turn and that its way to the goal leads through, into work.ai.cracks: the tile behind such a wall is
// just the wall's 10 steps (Crack in tools/mapconv.py) farther than the wall. With a shorter way around it is nearer.
ROOM(score, aiWalls) static void aiWalls() {
  const AWUnit &u = selected();
  work.ai.cracks = 0;
  // A broken wall makes its way 8 steps shorter than on the card's map. All 8 (or none): the map's way leads over it anyway (or not at all), and the map's step
  // at the wall is good, it keeps a unit from wandering back. Something between: the map leads a longer way around, so the true way counts.
  work.ai.deep = 2;
  if (kept.broken && work.ai.goalB != 255 && !(nearness(u.c, u.r) - routeAt(u.c, u.r, u.kind(), work.ai.goalB, 0) & 7)) work.ai.deep = 0;
  if (isPlane(u.kind()) || !(Heavy >> u.kind() & 1)) return;
  for (int i = 0; i < mapHdr.cracks; i++) {
    const int c = crackAt(i)[0], r = crackAt(i)[1] & 31;
    if (kept.broken >> i & 1 || dist(u.c, u.r, c, r) > unitMove[u.kind()] + unitReach(u.kind())) continue;
    const int at = nearness(c, r), here = nearness(u.c, u.r);
    bool way = work.ai.goalB == 255 && here < at;
    for (int d = 0; d < 4 && here <= at - 10; d++) {
      const int x = c + dirCR[d][0], y = r + dirCR[d][1];
      way |= unsigned(x) < mapW && unsigned(y) < mapH && nearness(x, y) == at - 10;
    }
    if (way) work.ai.cracks |= 1 << i;
  }
}

// Scores one tile the unit can reach.
ROOM(score, aiScoreTile) static void aiScoreTile(int c, int r) {
  AWUnit &u = selected();
  int reach = unitReach(u.kind());
  bool foot = isFoot(u.kind());
  // a unit it knows about stands there (a hidden enemy's tile looks free)
  uint8_t e = unitAt(selSide ^ 1, c, r);
  if (e != 255 && !hidden(e)) return;
  int score = 0;
  if (unloading && c == u.c && r == u.r) return;   // it gets out, if any tile is free
  if (e == 255 && (c != u.c || r != u.r)) {
    uint8_t o = unitAt(selSide, c, r);
    if (o != 255) {   // only onto a ferry
      if (role != 1 || unloading || !canBoard(o) || unitOf(selSide, o).kind() == Assist) return;
      score = 500;
    }
  }
  // get closer to the goal along a real route (enemy units: straight), prefer cover
  int closeness = nearness(c, r);
  uint8_t cover = isPlane(u.kind()) ? 0 : coverAt(c, r);   // planes get no cover
  score += (mind(DOn) ? mind(DPush) : 4) * closeness;
  // Capture, the enemy HQ most of all. New in Arduwars FX: a unit that can not capture stands next to a
  // building that is not the AI's, not on it (in 1.1 a tank parked on the HQ and blocked the infantry),
  // and no unit stays on the AI's own shops (they blocked the buying on ISLANDS). A unit on its own lab stays
  // there: the AI sees the whole map (step 10).
  uint8_t b = buildingAt(c, r);
  if (b != 255 && (!mine(b) ? !foot : isShop(bldKind))) score -= mind(DOn) && mine(b) ? 250 : 16;
  else if (b != 255) score += !mine(b) ? (bldKind ? 200 : 1000) : bldKind == Lab ? 64 : 0;
  // Infantry on a building it can take captures it, an enemy next to it or not (it fought instead), and finishes
  // what it started: leaving the building starts the capture over.
  bool take = b != 255 && !mine(b) && foot;
  const bool shop = isShop(bldKind) && moveClass(u.kind()) < 2;   // no land unit heals on a shop, it is in the way there
  if (mind(DHeal) && !shop && u.health < FullHealth && b != 255 && mine(b) && heals(bldKind, u.kind())) score += mind(DHeal) * cash(u, 1) / 16;
  AWUnit there = u;   // as it would stand on this tile
  there.c = c;
  there.r = r;
  if (c != startC || r != startR) there.fortified = 0;
  if (take && c == startC && r == startR) score += 200;
  // attack (guns only without moving), and how close the nearest enemy it knows is
  int tileTarget = 255, hit = 0, near = 255;
  bool kills = false;
  int shot = !unloading && (!staysToShoot(u.kind()) || (c == startC && r == startR)) ? reach : 0;   // how far it hits from this tile
  for (uint8_t i = 0; i < enemyCount(); i++) {
    AWUnit &e = enemy(i);
    if (hidden(i)) continue;
    uint8_t d = dist(e.c, e.r, c, r);
    if (d < near) near = d;
    if (d > shot || take) continue;
    int v = aiValue(e);
    if (mind(DOn) && v) {
      const int plan = damage(u, e);
      const bool dead = plan >= e.health;
      const int won = cash(e, plan) + (dead && skillOn(selSide) == Pip ? cash(u, min(FullHealth - u.health, 3)) : 0);
      v = 10 * (v - plan) + (mind(DWorth) * won + mind(DKill) * dead * 10 * unitPrice[e.kind()]) / 16 + 8 * mind(DEager) + 1;
      if (!dead && d == 1 && reach == 1 && unitReach(e.kind()) == 1) {
        AWUnit left = e;
        left.health -= plan;
        v -= mind(DBack) * cash(u, damage(left, there, true)) / 16;
      }
      if (v > hit) kills = dead;
    }
    if (v > hit) { hit = v; tileTarget = i; }
  }
  // Movement (new in Arduwars FX): with an enemy within 3 tiles cover counts double. No hit from this tile:
  // 4 off within 2 tiles of an enemy (no free hits), and 20 off next to one for a unit with reach over 1.
  score += near <= 3 ? 2 * cover : cover;
  if (mind(DDanger)) score -= mind(DDanger) * (384 - mind(DBold) * match.unitCount[selSide]) * (dangerAt(there, kills ? tileTarget : 255) / 8) / (16 * 48);
  if (hit) score += mind(DOn) ? hit : 100 + 10 * hit;
  else score -= (role == 2 && near <= 10 ? 100 : 0) + (near <= 2 ? 4 : 0) + (reach > 1 && near <= 1 ? 20 : 0);
  uint8_t wall = 255;
  if (!hit && !take) for (int i = 0; i < mapHdr.cracks; i++) {   // a cracked wall in its way: as good as a building to take. A unit that can not break it leaves the place beside it free
    const int d = dist(c, r, crackAt(i)[0], crackAt(i)[1] & 31);
    if (work.ai.cracks >> i & 1 && d <= reach) {
      score += 200;
      if (d <= shot) { wall = i; if (staysToShoot(u.kind())) score += 16 * mind(DSlip); }   // a gun in its place shoots at every level. Out of it, it goes to a tile to shoot from next turn
      break;
    }
    if (d == 1 && !(Heavy >> u.kind() & 1) && !(kept.broken >> i & 1)) score -= 250;
  }
  // a random 0-3 on top only decides between tiles that tie
  if (mind(DSlip)) score += nextRandom() * mind(DSlip) / 16;
  score = 4 * score + (nextRandom() >> 6);
  if (score > work.ai.best) { work.ai.best = score; work.ai.bestC = c; work.ai.bestR = r; work.ai.target = tileTarget; work.ai.wall = wall; }
}

// Scores every tile the unit can reach, a picture after every 18 tiles: as many as fit between two pictures (6 took a tenth longer for the whole turn).
// The picture is drawn from here, not from aiScoreTile: the stack would get too deep.
// shown: a picture before them too, its part of the program comes while the last one is sent.
DOOR(score, void, aiScore, (bool shown), (shown))
static void aiScoreIn(bool shown) {
  if (shown) mapPicture();
  aiWalls();
  work.ai.best = -32000;
  work.ai.target = 255;
  int n = 18;
  for (int i = 0; i < RangeTiles; i++) {
    if (!(way[i] >> 4)) continue;
    aiScoreTile(rangeC + i % RangeSize, rangeR + i / RangeSize);
    if (!--n) { n = 18; mapPicture(); }
  }
}

// The camera glides to tile (c, r) when the player can see it.
ROOM(goal, aiShow) static void aiShow(uint8_t c, uint8_t r) {
  if (!skipping && !isFog(c, r)) glideCam(centerX(c, r), centerY(c, r));
}

// Only the tile the unit stands on can be chosen: a held or ambushed unit attacks from where it stands.
ROOM(goal, aiStay) static void aiStay() {
  memset(way, 0, sizeof way);
  way[wayAt(selected().c, selected().r)] = 16;
}

// One unit's move: plan in pieces, walk (hidden in the player's fog), then attack, capture or fortify.
// only: a unit without a target waits for a later round, false.
ROOM(goal, aiMove) static bool aiMove(bool only) {
  AWUnit &u = selected();
  mapPicture();   // the last unit's draw list rebuild and the range flood each get their own picture
  floodRange();
  rangeOn = false;
  mapPicture();
  aiGoal();
  aiScore(true);
  // Hold position: the map sets player 2's seen bit (only player 1's units use it). The unit stops holding for good
  // once its plan attacks, else it stays on its tile. reinforce() clears the bit on a release day, see tools/mapconv.py.
  if (u.seen) {
    if (work.ai.target == 255) {
      aiStay();
      aiScore(false);
      if (mind(DClaim) && isFoot(u.kind())) work.ai.goalB = 255;   // it goes nowhere: the building it looked at stays free for the others
    } else u.seen = 0;
  }
  const uint8_t wall = u.seen ? 255 : work.ai.wall;
  if (wall != 255) only = false;   // a wall is broken early: the others walk through
  if (only && work.ai.target == 255) return false;
  if (mind(DClaim) && isFoot(u.kind()) && work.ai.goalB != 255) setBit(claimed, work.ai.goalB);
  uint8_t target = work.ai.target, bestC = work.ai.bestC, bestR = work.ai.bestR, carrier = unitAt(selSide, bestC, bestR);
  tracePath(bestC, bestR);
  mapPicture();
  // The path follows the AI's knowledge: it may run into a hidden enemy.
  bool ambushed = cutAtAmbush();
  // The camera goes there first, then the unit is done: a list made on the way would hold a look the screen does not have.
  bool watched = !skipping && (ambushed || !isFog(startC, startR) || !isFog(bestC, bestR));
  if (pathLength) { if (watched) aiShow(startC, startR); }
  else if (!unloading) {
    if (target != 255) aiShow(enemy(target).c, enemy(target).r);
    else if (toTake(u) != 255) aiShow(u.c, u.r);
  }
  u.moved = 1;   // the walk's end draws it as done
  if (pathLength) {
    if (watched) {
      walkPath();
    } else {   // all in the player's fog: no walk to watch
      u.c = bestC;
      u.r = bestR;
      u.fortified = 0;
      setHigh(u);
      if (!unloading) moveCargo(startC, startR);
      refreshMap();
    }
    aiLook();
  }
  if (unloading) {   // out of a carrier: no attack, no capture. It stays inside when it found no tile
    unloading = false;
    if (!pathLength) setBit(match.cargo[selSide], selUnit);
    refreshMap();
    return true;
  }
  if (!ambushed && carrier != 255 && carrier != selUnit) {   // it walked onto a ferry
    setBit(match.cargo[selSide], selUnit);
    refreshMap();
    return true;
  }
  // Ambushed: the plan is off. It attacks from where it stands (reach 1 only, it has moved), no capture.
  if (ambushed) {
    if (!hurry()) dialog(TX(LOCA_ambush), true);
    aiStay();
    aiScore(false);
    target = work.ai.target;
    mapPicture();
  }
  if (target != 255) {
    AWUnit &e = enemy(target);
    aiShow(e.c, e.r);
    fight(target);   // the unit may be gone after this
    return true;
  }
  int b = toTake(u);
  if (!ambushed && b != 255) {
    aiShow(u.c, u.r);
    capture(b);
    return true;
  }
  if (!ambushed && wall != 255) {
    aiShow(crackAt(wall)[0], crackAt(wall)[1] & 31);
    breakWall(wall);
    return true;
  }
  // a ferry next to the building it goes to: the first soldier inside moves next (aiPlay), out onto the building
  uint8_t k = cargoAt(selSide, u.c, u.r, 0);
  if (k != 255 && work.ai.goalB != 255 && dist(u.c, u.r, work.ai.goalC, work.ai.goalR) == 1) {
    clearBit(match.cargo[selSide], k);
    unitOf(selSide, k).moved = 0;
    selUnit = k;
    unloading = true;
    return true;
  }
  // it stayed with nothing to attack or capture: it signals, land units with an enemy near and all with a full bar fortify
  if (!pathLength && !ambushed && !inside(selSide, selUnit) && canSignal() && (moveClass(u.kind()) > 1 || !enemyNear())) {
    aiShow(u.c, u.r);
    signalNow();
    return true;
  }
  if (!pathLength && moveClass(u.kind()) < 2) u.fortified = 1;
  if (!pathLength) refreshMap();
  return true;
}

// What a unit of kind k is worth against the enemy units it saw: the cash one attack on each of them would destroy.
ROOM(shop, shopValue) static uint16_t shopValue(uint8_t k) {
  AWUnit u;
  u.type = k;
  u.health = FullHealth;
  uint16_t v = 0;
  for (uint8_t i = 0; i < enemyCount(); i++) {
    if (hidden(i)) continue;
    AWUnit &e = enemy(i);
    uint8_t hit = damage(u, e);
    if (hit > e.health) hit = e.health;
    v += hit * unitPrice[e.kind()];
  }
  return v;
}

// The same with all it thinks of: the cash of its attack less that of theirs, per cash it costs. A small army of every sort counts too, so that it
// buys well before it sees anybody.
ROOM(shop, shopWorth) static int shopWorth(int k) {
  AWUnit u = {}, e = {};
  u.type = k;
  u.health = e.health = FullHealth;
  u.c = e.c = bldC;   // at the shop: the same cover for both
  u.r = e.r = bldR;
  ROOM(shop, usual) static const uint8_t usual[6] = { 0, 0, Scout, Assist + 1, FirstPlane - 3, FirstPlane };   // Soldiers, Scout, Tank, Artillery, Heli
  int v = 0;
  for (int i = -6; i < enemyCount(); i++) {
    if (i >= 0) {
      if (hidden(i)) continue;
      e = enemy(i);
    } else e.type = usual[i + 6];
    v += (cash(e, damage(u, e)) - mind(DBuyBack) * cash(u, damage(e, u, true)) / 16) * (i < 0 ? 1 : 2);
  }
  if (unitReach(k) > 1 && v > 0) v = v * (16 + mind(DGun)) / 16;
  return max(64 * v / (unitPrice[k] + 10 * mind(DBuyCost)), 1);
}

// The AI's turn: its units one by one, then it buys, then it ends the turn.
// Buying: the shipyards first, the airports next, the workshops last, each free shop one unit: the one that is worth the most
// against the enemy units it saw (shopValue). Nothing seen: the cheapest, a ship only when the player can have ships.
// Workshops sell only foot units while these are fewer than 3 or under half the army (the smarter computer: not from 16,000 cash on). One BULWARK for every 6 units.
// A ferry (AIRLIFT, LANDER) when it has none and a soldier is stranded.
// No land unit or plane that has no route to the enemy HQ (but foot units while it has fewer than 3): on ISLANDS it
// filled up on units that could never leave its island.
// With 5 or more ships it buys no ship (it filled its army with them), with 5 or more planes no plane.
// Counted once a turn: several shipyards or airports can go past 5.
// Saving: with 8 or more units and less than 220 (enough for any unit) a coin decides each turn: buy nothing, or buy as usual.
// The skill, once it is charged and helps now: 6 health missing for NEVER GIVE UP and PATCH UP, a building under capture for FORECLOSURE, FUNNEL
// FUNDS always, SPARE PARTS when a hurt unit can destroy an enemy near it, the others with 2 enemy units in sight.
// What its units can do this turn with the skill as it is, in cash: each its best attack as the crow flies (SPARE PARTS: with the health it gets back), or its best building.
ROOM(skill, aiStrike) static int aiStrike() {
  const int skill = skillOn(selSide);
  int sum = 0;
  for (int i = 0; i < match.unitCount[selSide]; i++) {
    const AWUnit &u = unitOf(selSide, i);
    if (inside(selSide, i)) continue;
    const int reach = unitReach(u.kind()), steps = skill == Wicket ? min(2 * unitMove[u.kind()], int(RangeHalf)) : unitMove[u.kind()];
    int most = 0;
    for (int k = 0; k < enemyCount(); k++) {
      const AWUnit &e = enemy(k);
      if (hidden(k) || distance(u, e) > (staysToShoot(u.kind()) ? reach : steps + reach)) continue;
      const int hit = damage(u, e);
      most = max(most, cash(e, hit) + (skill == Pip && hit >= e.health ? cash(u, min(FullHealth - u.health, 3)) : 0));
    }
    // a building it can walk to: the points it takes off, a day's pay for all of them, an HQ counts more
    if (isFoot(u.kind())) for (int b = 0; b < buildingCount; b++) {
      readBuilding(b);
      if (mine(b) || dist(bldC, bldR, u.c, u.r) > steps || FarAway - routeAt(u.c, u.r, u.kind(), b) > steps) continue;   // the route is on the card: only for the near ones
      const int on = unitAt(selSide, bldC, bldR);
      if (on != 255 && on != i) continue;
      most = max(most, min(u.health << (bldKind && skill == Vree), int(on == i ? match.buildings[b].capture : fullCapture(bldKind))) * (bldKind ? 13 : 100));
    }
    sum += most;
  }
  return sum;
}
DOOR(skill, bool, aiSkill, (bool last), (last))
static bool aiSkillIn(bool last) {
  int hurt = 0, take = 0, foes = 0, parts = 0;
  const int who = leads.who[selSide];
  if (mind(DUlt)) {
    if (last != (who == Twins || who == Sable)) return false;
    int gain = 0;
    if (who == Tomas || who == Sable) for (selUnit = 0; selUnit < match.unitCount[selSide]; selUnit++) {
      const AWUnit &u = selected();
      gain += who == Tomas ? cash(u, min(FullHealth - u.health, 2)) : inside(selSide, selUnit) ? 0 : dangerAt(u, 255) / 8;   // what the enemies it knows could hit, if they still saw it
    } else {
      gain = -aiStrike();
      leads.signal[selSide] |= SkillUsed;
      gain += aiStrike();
      leads.signal[selSide] &= ~SkillUsed;
    }
    return who == Twins || gain >= (who == Sable ? 1 : 32 * mind(DUlt));   // Sable: any danger at all, waiting lost matches
  }
  for (int i = 0; i < match.unitCount[selSide]; i++) {
    AWUnit &u = unitOf(selSide, i);
    hurt += FullHealth - u.health;
    take += toTake(u) != 255;
    if (u.health < 8) for (int k = 0; k < enemyCount(); k++)   // as the crow flies. A gun that shoots far stays where it is
      parts += !hidden(k) && damage(u, enemy(k)) >= enemy(k).health && distance(u, enemy(k)) <= strikeSteps(u.kind());
  }
  for (int i = 0; i < enemyCount(); i++) foes += !hidden(i);
  return who == Twins || (who == Vree ? take > 0 : who == Tomas ? hurt > 5 : who == Pip ? parts > 0 : foes > 1 && (who != Mira || hurt > 5));
}
DOOR(goal, void, aiRounds, (), ())
static void aiRoundsIn() {
  for (int round = mind(DOrder) ? 0 : 2; round < 3; round++)   // guns and the RAM with a target, all with a target, all
  for (stranded &= 0xF0, selUnit = 0; selUnit < match.unitCount[selSide] && !winner;)
    if (selected().moved || (!round && unitReach(selected().kind()) < 2 && selected().kind() != Ram) || !aiMove(round < 2 && !unloading)) selUnit++;
    else if (!unloading) selUnit = 0;   // a unit may be gone: the last one took its place
}
// Its way is closed: from its workshop a cracked wall stands on the shortest way to a building that is not its own, and it has no unit that can break it.
// On the way: both parts of the way and the wall's 10 steps are together as long as the way.
ROOM(shop, aiShut) static bool aiShut() {
  for (int i = 0; i < match.unitCount[selSide]; i++) if (Heavy >> unitOf(selSide, i).kind() & 1 && moveClass(unitOf(selSide, i).kind()) < 2) return false;
  for (int i = 0; i < mapHdr.cracks; i++) if (!(kept.broken >> i & 1)) {
    const int c = crackAt(i)[0], r = crackAt(i)[1] & 31;
    for (int s = 0; s < buildingCount; s++) {
      readBuilding(s);
      if (!mine(s) || bldKind != 2) continue;
      const int sc = bldC, sr = bldR, there = routeAt(c, r, Scout, s);
      for (int b = 0; there && b < buildingCount; b++) if (!mine(b)) {
        const int on = routeAt(c, r, Scout, b), all = routeAt(sc, sr, Scout, b);
        if (on && all && on + there - FarAway - 8 >= all) return true;
      }
    }
  }
  return false;
}
DOOR(shop, void, aiBuy, (), ())
static void aiBuyIn() {
  bool yard = false;   // the player can have ships
  int ferries = 0, planes = 0, ships = 0, infantry = 0, units = match.unitCount[selSide], i;
  for (i = buildingCount; i--;) { readBuilding(i); yard |= bldKind == 4 && ownerOf(i) == uint8_t(2 - selSide) && (!mind(DOn) || seenBy(selSide, bldC, bldR)); }
  AWUnit *own = &unitOf(selSide, 0);
  for (i = units; i; i--, own++) {
    int k = own->kind();
    infantry += isFoot(k);
    ferries += isFerry(k);
    int cls = moveClass(k);
    if (cls == 3) ships++;
    else if (cls == 2) planes++;
  }
  int free = 0;   // buildings to take
  if (mind(DGrab)) for (i = 0; i < buildingCount; i++) free += !mine(i);
  uint8_t hq = enemyHQ(selSide);
  bool shut = aiShut();
  for (int top = 4; top > 1; top--) if (top == 2 || (top == 4 ? ships : planes) < (mind(DOn) ? mind(DFleet) : 5))   // the building kind of this round: shipyards, airports, workshops
  for (uint8_t b = 0; b < buildingCount && match.unitCount[selSide] < MaxUnits; b++) {
    readBuilding(b);
    if (!mine(b) || bldKind != top || unitOn(bldC, bldR)) continue;
    if (shut && top > 2) continue;
    uint8_t choice = 255;
    const bool rich = mind(DGrab) && match.money[selSide] >= 160;   // cash piles up: it buys the best unit, not one more Soldier
    bool foot = top == 2 && !rich && (infantry < 3 || infantry < units / 4);
    int best = 0;
    for (uint8_t k = 0; k < KindCount; k++) {
      int cls = moveClass(k), sold = cls + 1;   // where it is sold, the building kinds 2 to 4
      if (!cls) sold = 2;
      if (sold != top) continue;
      if (!canPay(k) || (shut ? !(Heavy >> k & 1) : foot && cls)) continue;   // the way is closed: only a unit that opens it, or it saves for one
      const bool grab = !rich && infantry < free * mind(DGrab) / 16;
      if (top == 2 && !shut && grab && k) continue;
      if (!shut && !grab && mind(DFoot) && !cls && infantry >= max(4, units * mind(DFoot) / 16) && canPay(Assist)) continue;   // enough of them
      if (top < 4 && (cls || infantry >= 3) && hq < buildingCount && !routeAt(bldC, bldR, k, hq)) continue;   // no enemy HQ: any. Ships have no route to a land HQ
      mapPicture();
      int v = mind(DOn) ? shopWorth(k) * (256 - (nextRandom() >> 2)) / 256 : shopValue(k) >> (nextRandom() >> 6);
      if (isFerry(k) && (mind(DOn) ? 3 * ferries < (stranded & 15) : !ferries && stranded & 15)) v = 1 << 30;   // one at a time
      if (v > best || (choice == 255 && !isFerry(k) && (top < 4 || yard))) { best = v; choice = k; }
    }
    if (choice == 255) continue;
    addUnit(selSide, choice, bldC, bldR);
    shut = false;
    infantry += isFoot(choice);
    ferries += isFerry(choice);
    mapPicture();
  }
}
static __attribute__((noinline)) void aiPlay() {
  selSide = match.side;
  if (leads.charge[selSide] == FullCharge && aiSkill(false)) useSkill();
  stranded <<= 4;
  if (mind(DClaim)) memset(claimed, 0, sizeof claimed);
  aiRounds();
  if (winner) return;
  aiBuy();
  if (mind(DUlt) && leads.charge[selSide] == FullCharge && aiSkill(true)) useSkill();   // the two that work through the enemy's turn, now that all units stand
  endTurn();   // new units show from the next turn on: a draw list rebuild here would make a picture late
}
