#pragma once
// The isometric map view: camera, cursor and drawing.
//
// Projection: tile (c, r) has its 48x48 picture at x = (c-r)*24 + originX, y = (c+r)*12 on the map picture.
// Its ground diamond: top corner at (24, 16), center (24, 28), bottom corner (24, 40) in the picture.
// The terrain and the buildings of a map are one picture on the SD card (tools/dxcard.py). The screen buffer keeps the
// part on screen (Device.h, bits 2-3). A pan moves the whole buffer and reads only the new edge from the card.
// On it lies the draw list: cursor, units, owner marks, and the tops of trees, mountains and buildings that stand in
// front of a unit or the cursor. Only what changed is drawn again: drawMap collects rectangles and draws each one from
// the map picture up (redraw).

// What the screen shows (enter in Turn.h).
enum class AWScene : uint8_t { Map, Black, Battle, Story, Menu, Title, Tiles, Picker };   // Menu: the results
AWScene scene;
static void glints(bool on);
// The picture is sent: from here on it may be drawn into.
static __attribute__((noinline)) void sent() { gfx_wait(); glints(false); }

uint24_t mapGrid;         // address: one byte per tile
uint8_t *tallBits;        // in the pool, behind the map's record:  tiles with a tree or mountain top, bit r*32 + c
// The start of a map's record (tools/dxcard.py).
struct AWMapHeader { uint8_t w, h, count, wide; } mapHdr;   // size in tiles, the building count, the width of the map picture on the card in 256 pixels
#define mapW mapHdr.w
#define mapH mapHdr.h
#define buildingCount mapHdr.count
uint32_t mapPics[5];      // card blocks: the map picture as V, H, S, U, C (tools/dxcard.py)
uint24_t mapRoutes;        // address: the AI's route maps, in the card's data part
uint24_t mapFirstBuilding; // address: per diagonal c+r its first building
uint24_t mapBuildings;     // address: 7 bytes per building, back to front
int16_t originX;
int16_t shownX, shownY;   // the camera of the picture in the screen buffer

int16_t camX, camY;       // map picture pixel at the top left of the screen
uint8_t cursorC, cursorR;   // the tile under the screen center
bool cursorOn;              // false when the screen center is off the map
uint8_t pictureCount;     // counts pictures, for the marching outline of the range
uint8_t viewer;           // the side whose view the screen shows: whose turn it is, the human's in 1 PLAYER

// The selected unit on its walk: drawn at a pixel position instead of its tile, in the cursor's part
// of the draw list.
uint8_t walkC, walkR;                       // the tile it walks into
int16_t walkX, walkY;                       // its picture on the map picture

// In Turn.h: the letters, for the health number, and the top bar over the map.
extern uint8_t printY;
static void printChar(char c);
static void drawTopBar();
static void prepareTopBar();
static void drawBadge(int x, int y, uint8_t health);
constexpr uint8_t MapTop = 11;   // the top bar covers the rows above
constexpr uint8_t CenterY = (HEIGHT + MapTop) / 2;   // middle of the map below the top bar

// In Rules.h: the selected unit, and the move range and the movement arrow, drawn under the units.
extern uint8_t selUnit;
// Unit i of a side, and the selected unit. Shared calls: the lookup is long on this chip.
static __attribute__((noinline)) AWUnit &unitOf(uint8_t side, int i) {
  if (side) i += MaxUnits;
  return match.units[0][i];
}
static AWUnit &selected() { return unitOf(selSide, selUnit); }
// The other side's units.
static AWUnit &enemy(uint8_t i) { return unitOf(selSide ^ 1, i); }
// The owner of building i: 0 nobody, 1 player 1, 2 player 2.
static __attribute__((noinline)) uint8_t ownerOf(uint8_t i) { return match.buildings[i].owner; }
static __attribute__((noinline)) uint8_t enemyCount() { return match.unitCount[selSide ^ 1]; }
static void drawTiles(uint8_t phase, bool fog, bool ground);
struct AWRect;
static bool inTiles(int8_t c, int8_t r, bool fog);
static __attribute__((noinline)) bool drawArrow(const AWRect *load = nullptr);

// Bar: capture points left of a building, frame = points.
// Mark frames: 0-1 owner flags, 3 the crate on a loaded carrier (2 is kept for the story's escort star).
enum class AWPic : uint8_t { Top, Cursor, Mark, Bar, UnitA, UnitB, UnitADone, UnitBDone };
constexpr uint8_t PicFortified = 0x80;   // added to a unit's pic: sandbags at its feet. Bits 4-5: its facing.
constexpr uint8_t PicKind16 = 0x40;      // added to a unit's pic: kind 16 and up (the frame byte holds 4 kind bits)
struct AWDrawItem {
  uint8_t key;            // draw order: diagonal c+r times 4, then top 0, mark 1, cursor 2, unit 3
  AWPic pic;
  uint8_t frame;          // units: the kind's low 4 bits + 16 * health
  uint8_t unit;           // units: the unit, player 2 from MaxUnits on. Tops: the tile's column (the row: key / 4 - column)
  int16_t x, y;           // on the map picture
};
// The draw list: first the units' part (units, owner marks, tops in front of units), made for the screen
// plus ListMargin around it, then the cursor's part (cursor and the tops in front of it), made per picture.
constexpr int ListMargin = 32;
constexpr uint8_t MaxListItems = 88;
constexpr uint8_t MaxDrawItems = MaxListItems + 8;
AWDrawItem drawItems[MaxDrawItems];
uint8_t drawOrder[MaxDrawItems];   // item numbers sorted by key
uint8_t drawCount, listCount, drawLimit;
int16_t winX0, winY0;              // top left of the map picture area the list covers
constexpr int ListW = WIDTH + 2 * ListMargin, ListH = HEIGHT + 2 * ListMargin;   // its size

// Buildings in that area, for the tops in front of the cursor.
struct AWNearBuilding { uint8_t c, r, top; int16_t x, y; };
constexpr uint8_t MaxNear = 16;
AWNearBuilding nearBuildings[MaxNear];
uint8_t nearCount;

uint8_t idleStep[2 * MaxUnits];    // the idle step each unit shows. They catch up a few per picture (idle)
constexpr uint8_t Missed = 8;      // added to a unit's step: it is not drawn yet (drawUnit)
AWRect cursorRect;                 // where the cursor's part of the list shows, on the map picture. Its tops stay inside
AWRect dirty, dirtyNext;           // to draw again, on the map picture. dirtyNext: only drawn over, nothing there uncovers the map (the cursor's new place, its blink)
AWRect later;                      // to draw again when there is time, from the top: new fog, units that changed, what a box covered
AWRect arrowBox;                   // the arrow's place, while there is one
AWRect boxed;                      // on screen: what the boxes cover now
uint8_t spot;                      // a card is open (orderCard): the map is dark but for this unit (AWDrawItem) + 1, NoUnit for none, 0 no card
constexpr uint8_t NoUnit = 255;
bool cardHit;                      // the map was drawn again under it
bool barChanged;                   // the top bar shows something else
bool drawAll;                      // draw the whole view again
bool mapNew;                        // the map picture on screen is of another map: read all of it
bool cursorBlink;
uint8_t late;                           // so many pictures the dirty rectangle has waited, at most MaxLate
constexpr uint8_t MaxLate = 6;
bool listMade;                          // this picture made the draw list again: work enough, no idle steps

// Big-endian reads from the card's data.
static uint16_t fxRead16() { uint16_t v = FX::readPendingUInt8() << 8; return v | FX::readPendingUInt8(); }
static uint24_t fxRead24() { uint24_t v = uint24_t(fxRead16()) << 8; return v | FX::readPendingUInt8(); }

// One byte of the card's data at an address.
__attribute__((noinline)) uint8_t fxPeek(uint24_t at) {
  FX::seekData(at);
  return FX::readEnd();
}

#include "Fog.h"

// Carrying (new in Arduwars FX): the Assist and the AIRLIFT hold 1 foot unit each.
// A unit inside keeps its carrier's tile and has its bit in match.cargo: it is not drawn, selected or attacked.
static __attribute__((noinline)) bool inside(uint8_t side, uint8_t i) {
  if (side) i += MaxUnits;   // player 2's bits follow player 1's
  return bitAt(match.cargo[0], i);
}
static bool capacity(uint8_t kind) { return kind == Assist || kind == Airlift || kind == Lander; }
// Planes fly (new in Arduwars FX): drawn this many pixels higher, their shadow (sandbags frame 1) on their tile.
// Their health number and crate stay on the ground (32 bytes instead of 112, user 2026-11-30).
constexpr uint8_t PlaneLift = 14;
// The first unit of a side from unit `from` on that is inside the carrier on (c, r), 255 for none.
// The first unit of a side from unit `from` on that stands on (c, r), 255 for none. from + InCarrier: that is inside the carrier there.
constexpr uint8_t InCarrier = 0x80;
static __attribute__((noinline)) uint8_t findUnit(uint8_t side, uint8_t c, uint8_t r, uint8_t from) {
  bool in = from & InCarrier;
  for (from &= InCarrier - 1; from < match.unitCount[side]; from++) {
    AWUnit &u = unitOf(side, from);
    uint8_t uc = u.c, ur = u.r;   // 8-bit compares
    if (uc == c && ur == r && inside(side, from) == in) return from;
  }
  return 255;
}
static __attribute__((noinline)) uint8_t cargoAt(uint8_t side, uint8_t c, uint8_t r, uint8_t from) { return findUnit(side, c, r, from | InCarrier); }
// A unit of a side is inside the carrier on (c, r).
static bool loadOf(uint8_t side, uint8_t c, uint8_t r) { return cargoAt(side, c, r, 0) != 255; }

// The map's byte of tile (c, r) on the SD card: terrain in the low 3 bits, 8 for a bridge, the top's number + 1 above.
static __attribute__((noinline)) uint8_t gridByte(uint8_t c, uint8_t r, uint24_t base) {
  return fxPeek(base + uint16_t(r * mapW) + c);
}
// A unit on a bridge stands on its deck, 5 pixels up (user, 2026-11-29). On a hill 4 up, on a mountain 9 (user, 2026-12-01).
static __attribute__((noinline)) uint8_t liftAt(uint8_t c, uint8_t r) {
  uint8_t g = gridByte(c, r, mapGrid) & 15;
  return g & 8 ? 5 : g == 2 ? 9 : g == 6 ? 4 : 0;
}
// Starts a read at building i of the map record.
static __attribute__((noinline)) void seekBuilding(uint8_t i) { FX::seekData(mapBuildings + i * 7); }
// tileX, tileY, gridByte, seekBuilding: shared calls (noinline). Copied into every caller they cost about 400 bytes more.
static __attribute__((noinline)) int tileX(uint8_t c, uint8_t r) { return (int16_t(c) - r) * 24 + originX; }
static __attribute__((noinline)) int tileY(uint8_t c, uint8_t r) { return (c + r) * 12; }

// The camera that puts tile (c, r) in the middle of the map's part of the screen.
static int centerX(uint8_t c, uint8_t r) { return tileX(c, r) + 24 - WIDTH / 2; }
static int centerY(uint8_t c, uint8_t r) { return tileY(c, r) + 28 - CenterY; }
static void centerOn(uint8_t c, uint8_t r) {
  camX = centerX(c, r);
  camY = centerY(c, r);
}

// Rows of a picture on the card (blocks from StripBlock + n on) into the clip rectangle's rows: 128 columns, 8 rows a block, or 64 columns, 16 rows a block.
static __attribute__((noinline)) void screenRows(uint32_t n, uint8_t x, uint8_t w) {
  int wide = w >> 1, rows = 512 / wide;
  for (int y = clipY0; y < clipY1; y++) memcpy(gfx_fb + y * GFX_FB_STRIDE + (x >> 1), cardBlock(StripBlock + n + y / rows) + y % rows * wide, min(wide, uint8_t((clipX1 - x) >> 1)));
}

static void findCursor() {
  // Screen center to tile: undo the projection, relative to the top corner of tile (0, 0).
  int dx = camX + WIDTH / 2 - (originX + 24);
  int dy = camY + CenterY - 16;
  unsigned a = 2 * dy + dx, b = 2 * dy - dx, ca = a / 48, cb = b / 48;   // off the map to the left or top: a huge number
  cursorOn = ca < mapW && cb < mapH;
  cursorC = ca;
  cursorR = cb;
}

// The next n bytes of an open FX read.
static void fxReadBytes(uint8_t *to, int n) {
  for (; n; n--) *to++ = FX::readPendingUInt8();
}

static void loadMap(uint8_t index) {
  mapBytes = 0;
  clearCache(0);
  FX::seekData(mapList + 1 + index * 3);
  uint24_t at = fxRead24();
  FX::seekData(at);
  fxReadBytes((uint8_t *)&mapHdr, sizeof(mapHdr));
  for (uint8_t i = 0; i < 5; i++) mapPics[i] = StripBlock + fxRead24();
  mapPieces = fxRead24();
  uint16_t bytes = fxRead16(), first = fxRead16(), blds = fxRead16();
  mapRoutes = RouteData + fxRead24();
  // Baked by tools/mapconv.py (startData), copied as they are: the tall tiles, each side's first view (on its HQ),
  // the start owners and capture points.
  uint24_t tall = FX::at;
  FX::at += MaxMapSize * MaxMapSize / 8;
  // AWMatch from money to the units: the map's money, the views, the unit counts and its start units.
  fxReadBytes((uint8_t *)match.money, offsetof(AWMatch, cargo) - offsetof(AWMatch, money));
  fxReadBytes((uint8_t *)match.buildings, buildingCount);
  fxReadBytes(match.goal, sizeof(match.goal));
  fxReadBytes((uint8_t *)&match.goalLine, sizeof(match.goalLine));   // the map's win condition and its line
  // The rest is looked up all the time: it stays in RAM. The cache uses the end of the pool meanwhile.
  mapGrid = FX::at;
  mapFirstBuilding = mapGrid + first;
  mapBuildings = mapGrid + blds;
  uint16_t bits = mapH * (MaxMapSize / 8);   // the tall tiles and the fog, only the map's rows
  tallBits = pool + bytes;
  fogBits = tallBits + bits;
  clearCache(bytes + 2 * bits);
  for (int i = 0; i < bytes; i++) pool[i] = FX::readPendingUInt8();
  FX::at = tall;
  fxReadBytes(tallBits, bits);
  memset(fogBits, 0, bits);
  mapAt = mapGrid;
  mapBytes = bytes;
  originX = (mapH - 1) * 24;
  mapChanged = true;
  drawAll = mapNew = true;
  match.map = index;
}

// A picture at x, y on the map picture (at most 48 wide and high) reaches into the list's area.
static __attribute__((noinline)) bool inList(int x, int y) {
  return uint16_t(x - winX0 + 47) < ListW + 47 && uint16_t(y - winY0 + 47) < ListH + 47;
}

static void addDrawItem(int key, AWPic pic, int frame, int x, int y, int unit = 0) {
  if (!inList(x, y)) return;
  // ponytail: a full list drops the rest. 88 items fit both full armies with their marks.
  if (drawCount == drawLimit) return;
  drawItems[drawCount] = { uint8_t(key), pic, uint8_t(frame), uint8_t(unit), int16_t(x), int16_t(y) };
  uint8_t i = drawCount;
  for (; i > 0 && drawItems[drawOrder[i - 1]].key > key; i--) drawOrder[i] = drawOrder[i - 1];
  drawOrder[i] = drawCount++;
}

static void addTop(int key, AWPic pic, int frame, int x, int y, uint8_t c) {
  for (int i = 0; i < drawCount; i++) {
    AWDrawItem &d = drawItems[i];
    if (d.pic == pic && d.key == key && d.x == x && d.frame == frame) return;   // already there
  }
  addDrawItem(key, pic, frame, x, y, c);
}

// The top of tall tile (c, r) into the draw list.
static __attribute__((noinline)) void addTileTop(uint8_t c, uint8_t r) {
  addTop((c + r) * 4, AWPic::Top, (gridByte(c, r, mapGrid) >> 4) - 1, tileX(c, r), tileY(c, r), c);
}

// A unit or the cursor stands right behind tile (c, r): draw the tile's tree or mountain top again.
// Not in fog: a fogged top is never drawn again (no dark tops since 2026-11-28, 416 bytes), so what stands
// behind it shows over it.
static void addFront(uint8_t c, uint8_t r) {
  if (c >= mapW || r >= mapH || !bitAt(tallBits, r * 32 + c) || isFog(c, r)) return;
  addTileTop(c, r);
}

// A unit stands right behind tile (c, r): on (c-1, r), (c, r-1) or (c-1, r-1).
static bool standsBehind(uint8_t c, uint8_t r) {
  for (int side = 0; side < 2; side++)
    for (int i = 0; i < match.unitCount[side]; i++) {
      AWUnit &u = unitOf(side, i);
      unsigned dc = c - u.c, dr = r - u.r;
      if (dc < 2 && dr < 2 && (dc | dr)) return true;
    }
  return false;
}

// The units' part of the draw list, when the camera left the area of the last one.
static void prepareList() {
  listMade = true;
  winX0 = camX - ListMargin;
  winY0 = camY - ListMargin;
  int winX1 = winX0 + ListW, winY1 = winY0 + ListH;
  drawCount = nearCount = 0;
  drawLimit = MaxListItems;
  // Tiles in the area, a little generous: diagonal c+r and screen column c-r.
  int sLo = (winY0 - 48) / 12, sHi = winY1 / 12;
  int dLo = (winX0 - originX - 48) / 24 - 1, dHi = (winX1 - originX) / 24 + 1;
  for (int side = 0; side < 2; side++)
    for (uint8_t i = 0; i < match.unitCount[side]; i++) {
      AWUnit &u = unitOf(side, i);
      if ((walking && side == selSide && i == selUnit) || inside(side, i)) continue;
      int8_t c = u.c, r = u.r;
      int s = c + r, d = c - r;   // small numbers: 8-bit compares
      if (s < sLo || s > sHi || d < dLo || d > dHi) continue;
      if (side != viewer && isFog(c, r)) continue;   // hidden in the fog
      // unit bottom 6 pixels below the diamond center
      uint8_t before = drawCount;
      int y = tileY(c, r) + 10 - liftAt(c, r);
      int x = tileX(c, r) + 12;
      uint8_t key = (c + r) * 4 + 3;
      addDrawItem(key, AWPic(uint8_t(AWPic::UnitA) + side + 2 * u.moved + (u.facing << 4) + (u.fortified ? PicFortified : 0) + ((u.kind() & 16) << 2) ),
                  (u.kind() & 15) | u.health << 4, x, y, side * MaxUnits + i);
      if (drawCount == before) continue;
      if (capacity(u.kind()))   // a box per unit inside
        for (int k = 0, at = 0; (k = cargoAt(side, c, r, k)) != 255; k++, at += 9) addDrawItem(key, AWPic::Mark, 3, x + at, y + 18);
      if (!(side | i) && match.goal[0] == GoalEscort) addDrawItem(key, AWPic::Mark, 2, x + 7, y - 11);   // a story mission: the escort's star over its head
      addFront(c + 1, r);
      addFront(c, r + 1);
      addFront(c + 1, r + 1);
    }
  // Only the buildings on the diagonals near the area. A building picture may sit up to a tile off its tile.
  int s = (winY0 - 48 - 24) / 12;
  int i = fxPeek(mapFirstBuilding + max(s, 0));
  int sEnd = (winY1 + 24) / 12;
  seekBuilding(i);
  for (; i < buildingCount; i++) {
    uint8_t c = FX::readPendingUInt8();
    uint8_t r = FX::readPendingUInt8();
    if (c + r > sEnd) break;
    uint8_t kb = FX::readPendingUInt8(), kind = kb & 15;
    int top = kb >> 4;   // its picture: the kinds, player 2's HQ, the mirrored shipyard (tools/mapconv.py)
    int x = fxRead16();
    int y = fxRead16();
    if (!inList(x, y)) continue;
    // ponytail: past 16 buildings in the area, the cursor gets no building tops.
    if (nearCount < MaxNear) nearBuildings[nearCount++] = { c, r, uint8_t(top), int16_t(x), int16_t(y) };
    AWBuilding &b = match.buildings[i];
    bool fog = isFog(c, r);
    if (b.owner && !fog) addDrawItem((c + r) * 4 + 1, AWPic::Mark, b.owner - 1, x + 33, y + 7);   // at the building's top right
    if (b.capture < fullCapture(kind) && !fog) addDrawItem((c + r) * 4 + 1, AWPic::Bar, b.capture, tileX(c, r), tileY(c, r));
    if (!fog && (standsBehind(c, r) || behindIs(c, r, true)))
      addDrawItem((c + r) * 4, AWPic::Top, top, x, y, c);
  }
  FX::readEnd();
  // Fog edge: a seen tree or mountain stays bright over the fog behind it.
  for (int8_t s = max(sLo, 0); s <= min(sHi, int8_t(mapW + mapH - 2)); s++)
    for (int d = dLo + ((dLo ^ s) & 1); d <= dHi; d += 2) {
      int c = (s + d) >> 1, r = (s - d) >> 1;
      if (uint8_t(c) >= mapW || uint8_t(r) >= mapH || !bitAt(tallBits, r * 32 + c)) continue;
      if (isFog(c, r) || !behindIs(c, r, true)) continue;
      addTileTop(c, r);
    }
  listCount = drawCount;
}

// The tops of trees, mountains and buildings in front of tile (c, r).
static void addFronts(uint8_t c, uint8_t r) {
  addFront(c + 1, r);
  addFront(c, r + 1);
  addFront(c + 1, r + 1);
  for (int i = 0; i < nearCount; i++) {
    AWNearBuilding &b = nearBuildings[i];
    unsigned dc = b.c - c, dr = b.r - r;   // (1, 0), (0, 1) or (1, 1), or (0, 0): its own tile
    uint8_t own = !(dc | dr);   // on its own tile: its cover (frame + 16), after the cursor, hides the cursor's back half
    if (dc < 2 && dr < 2 && !isFog(b.c, b.r))
      addTop((b.c + b.r) * 4 + 2 * own, AWPic::Top, b.top | own << 4, b.x, b.y, b.c);
  }
}

// The cursor and what stands in front of it.
static void addCursor() {
  uint8_t c = cursorC, r = cursorR;
  int x = tileX(c, r);
  addDrawItem(arrowOn ? 0 : (c + r) * 4 + 2, AWPic::Cursor, 0, x, tileY(c, r) + 16);   // with the arrow: first, the arrow over it
  // A unit on the cursor's tile hides the cursor: a still arrow over its head. Not over a plane, it flies above the cursor.
  for (uint8_t i = 0; i < listCount; i++) {
    AWDrawItem &d = drawItems[i];
    if (d.pic >= AWPic::UnitA && d.key == (c + r) * 4 + 3 && d.x == x + 12 && uint8_t(((d.frame & 15) | (uint8_t(d.pic) & PicKind16) >> 2) - FirstPlane) >= FirstShip - FirstPlane)
      addDrawItem(d.key, AWPic::Mark, 4, d.x + 8, d.y - 8);
  }
  addFronts(c, r);
}

// The cursor's part of the draw list (cursor or walking unit), each picture the cursor changed tile,
// each picture of a walk, and after prepareList.
static void itemRect(const AWDrawItem &d, AWRect &to = dirty);
static void prepareCursor() {
  if (dirtyNext.x0 < dirtyNext.x1) grow(dirty, dirtyNext.x0, dirtyNext.y0, dirtyNext.x1, dirtyNext.y1);
  dirtyNext.x1 = dirtyNext.x0;
  if (cursorRect.x0 < cursorRect.x1) grow(dirty, cursorRect.x0, cursorRect.y0, cursorRect.x1, cursorRect.y1);   // where it was
  int n = 0;
  for (int i = 0; i < drawCount; i++)
    if (drawOrder[i] < listCount) drawOrder[n++] = drawOrder[i];
  drawCount = listCount;
  drawLimit = MaxDrawItems;
  if (walking && !(selSide != viewer && isFog(walkC, walkR))) {   // an enemy walk in the fog stays hidden
    AWUnit &u = selected();
    addDrawItem((walkC + walkR) * 4 + 3, AWPic(uint8_t(AWPic::UnitA) + selSide + (u.facing << 4) + ((u.kind() & 16) << 2)), (u.kind() & 15) | u.health << 4, walkX, walkY, selSide * MaxUnits + selUnit);
    addFronts(walkC, walkR);
    addFronts(u.c, u.r);
  }
  if (cursorOn && cursorShown) addCursor();
  cursorRect.x1 = cursorRect.x0;
  for (int i = listCount; i < drawCount; i++) itemRect(drawItems[i], walking ? dirty : dirtyNext);   // and where it is
}


// ---- The map picture from the card ----

// n pixels of a card block (2 a byte) from pixel `bit` on into the screen buffer at x.
RAMFUNC(awStrip) static void stripRow(const uint8_t *from, int bit, uint8_t *row, int x, int n) {
  from += bit >> 1; row += x >> 1;
  bit &= 1; x &= 1;
  if (bit == x) {
    if (x) { *row = (*row & 0x0F) | (*from++ & 0xF0); row++; n--; }
    for (; n > 1; n -= 2) *row++ = *from++;
    if (n) *row = (*row & 0xF0) | (*from & 0x0F);
    return;
  }
  for (; n; n--) {
    uint32_t v = bit ? *from++ >> 4 : *from & 15;
    if (x) { *row = (*row & 0x0F) | v << 4; row++; } else *row = (*row & 0xF0) | v;
    bit ^= 1; x ^= 1;
  }
}
// The part of a rectangle on the map picture that block b holds: bw x bh pixels, its top left at bx, by.
static void copyBlock(uint32_t b, int bx, int by, int bw, int bh, const AWRect &r) {
  int x0 = max(bx, r.x0), x1 = min(bx + bw, r.x1), y0 = max(by, r.y0), y1 = min(by + bh, r.y1);
  if (x0 >= x1 || y0 >= y1) return;
  const uint8_t *from = cardBlock(b) + (y0 - by) * (bw >> 1);
  for (; y0 < y1; y0++, from += bw >> 1) stripRow(from, x0 - bx, gfx_fb + (y0 - camY) * GFX_FB_STRIDE, x0 - camX, x1 - x0);
}
enum : uint8_t { PicV, PicH, PicS, PicU, PicC };
constexpr uint8_t blockBits[3][2] = { { 2, 8 }, { 8, 2 }, { 5, 5 } };   // V, H, S: block width and height as powers of 2
// The map picture in a screen rectangle, from the copy on the card that takes the fewest blocks.
static void fillMap(int x0, int y0, int x1, int y1) {
  if (x0 >= x1 || y0 >= y1) return;
  COUNT(map, (x1 - x0) * (y1 - y0));
  AWRect r = { int16_t(x0 + camX), int16_t(y0 + camY), int16_t(x1 + camX), int16_t(y1 + camY) };
  uint8_t best = 255, pic = 0;
  int c0 = 0, r0 = 0, c1 = 0, r1 = 0;
  for (int i = 0; i < 3; i++) {   // the pictures start 48 left of and 24 above the map (Left, Top in tools/dxcard.py)
    uint8_t wb = blockBits[i][0], hb = blockBits[i][1];
    int a = (r.x0 + 48) >> wb, b = (r.y0 + 24) >> hb, c = (r.x1 + 47) >> wb, d = (r.y1 + 23) >> hb;
    int n = (c - a + 1) * (d - b + 1);
    if (n < best) { best = n; pic = i; c0 = a; r0 = b; c1 = c; r1 = d; }
  }
  if (best > 1) {   // or a tile's own blocks: what a unit there covers (U), or the cursor (C)
    // the tile whose cursor place holds the top left corner: x = (c-r)*24 + originX, y = (c+r)*12 + 16
    for (uint8_t k = 0; k < 2; k++) {
      int w = k ? 48 : 24, h = k ? 24 : 40, ox = originX + (k ? 0 : 12);
      if (r.x1 - r.x0 > w || r.y1 - r.y0 > h) continue;
      int d = (r.x0 - ox + 24 * 64) / 24 - 64;   // c - r
      if (r.x1 > d * 24 + ox + w) continue;
      for (int s = (r.y0 + 24) / 12 + 1; s >= 0; s--) {   // c + r, a few tries
        if ((s + d) & 1) continue;
        int c = (s + d) >> 1, q = (s - d) >> 1;
        if (uint16_t(c) >= mapW || uint16_t(q) >= mapH) continue;
        int ty = s * 12 + (k ? 16 : -5 - liftAt(c, q));
        if (ty > r.y0) continue;
        if (r.y1 > ty + h) break;
        int t = q * mapW + c;
        int tx = d * 24 + ox;
        if (!k) copyBlock(mapPics[PicU] + t, tx, ty, 24, 40, r);
        else for (uint8_t j = 0; j < 2; j++) copyBlock(mapPics[PicC] + t * 2 + j, tx, ty + j * 12, 48, 12, r);
        return;
      }
    }
  }
  uint8_t wb = blockBits[pic][0], hb = blockBits[pic][1];
  for (int by = r0; by <= r1; by++)
    for (int bx = c0; bx <= c1; bx++)
      copyBlock(mapPics[pic] + by * (mapHdr.wide << (8 - wb)) + bx, (bx << wb) - 48, (by << hb) - 24, 1 << wb, 1 << hb, r);
}

// ---- The sea ----

// Sun glints 4 pixels wide that come and go from right to left, a step every 8 pictures: one per 48 columns on every other row. They are
// put into the finished picture before it is sent and taken out after it, so nothing else knows them and the card is not read.
// A glint shows where 4 pixels in a row are open sea (color 13).
static __attribute__((noinline)) void glints(bool on) {
  static uint8_t lit[12];   // a bit for each that shows
  if (scene != AWScene::Map && scene != AWScene::Story) return;
  uint8_t n = 0, time = uint8_t(pictureCount - !on) >> 3;
  for (int y = shownY & 1; y < HEIGHT; y += 2) {
    int m = (shownY + y) / 2 + 48, t = (time + m * 7) & 15;
    if (t > 7) continue;
    uint32_t look = 0x44440000u >> t * 4;   // turns 13 into 9
    for (int x = (m * 20 - shownX + 4800) % 48; x < WIDTH - 2; x += 48, n++) {
      uint8_t *p = gfx_fb + y * GFX_FB_STRIDE + (x >> 1);
      if (on && p[0] == 0xDD && p[1] == 0xDD) setBit(lit, n);
      if (!bitAt(lit, n)) continue;
      p[0] ^= look;
      p[1] ^= look >> 8;
    }
  }
  if (!on) memset(lit, 0, sizeof lit);
}

// ---- Drawing the view ----

static uint8_t itemKind(const AWDrawItem &d) { return (d.frame & 15) | (uint8_t(d.pic) & PicKind16) >> 2; }
static bool isPlane(uint8_t kind) { return uint8_t(kind - FirstPlane) < FirstShip - FirstPlane; }

// The place of an item on the map picture joins the dirty rectangle, and the cursor's rectangle (its tops do not count:
// they show only inside it).
static void itemRect(const AWDrawItem &d, AWRect &to) {
  int w = 16, h = 16, y = d.y;
  if (d.pic == AWPic::Top || d.pic == AWPic::Bar) return;
  if (d.pic == AWPic::Cursor) { w = 48; h = 24; }
  if (d.pic >= AWPic::UnitA) { w = 24; h = 24; if (isPlane(itemKind(d))) { y -= PlaneLift; h += PlaneLift; } }
  grow(cursorRect, d.x, y, d.x + w, y + h);
  grow(to, d.x, y, d.x + w, y + h);
}

// The picture of a unit, as a piece number.
static __attribute__((noinline)) uint16_t unitPiece(const AWDrawItem &d) {
  int which = (uint8_t(d.pic) & 15) - uint8_t(AWPic::UnitA);   // bit 0 the side, bit 1 done
  return (((which & 1) * KindCount + itemKind(d)) * 2 + (uint8_t(d.pic) >> 5 & 1)) * 8 + (which & 2 ? 0 : idleStep[d.unit] & 7);
}
// The card reads of a picture have a limit while the camera moves, so it never comes late: at the new edge a unit that
// needs one more read shows a picture later. The cursor's place is drawn once its units are in RAM (ready).
constexpr uint8_t ReadLimit = 3, ReadyLimit = 6;
bool limited;   // the edge is drawn now
uint8_t rangePhase;   // of the marching outline. It stands still while the camera moves: no time to draw it again
static bool noRead(uint16_t piece, uint8_t limit) { return (listMade || pictureReads >= limit) && findSlot(piece) < 0; }

enum : uint8_t { FromMap, FromGround, FromThings };
// The first piece of a top or a cover, piece MapPieces on, 12 per tile: every tile has its own, cut out of the map picture (tools/dxcard.py).
static uint16_t topPiece(const AWDrawItem &d) { return MapPieces + (((d.key >> 2) - d.unit) * mapW + d.unit) * 12 + (d.frame & 16 ? 4 : 0); }
// The place of a top on the map picture, as far as it shows in rectangle r.
static AWRect topRect(const AWDrawItem &d, const AWRect &r) {
  const AWBox &p = topBoxes[d.frame];
  return { int16_t(max(d.x + p.x0, r.x0)), int16_t(max(d.y + p.y0, r.y0)), int16_t(min(d.x + p.x1, r.x1)), int16_t(min(d.y + p.y1, r.y1)), 0 };
}
// A top only gives back what something covered: it is worth its card reads only over a unit, a mark, the cursor, the arrow,
// or shaded tiles. at: its place in the draw order. t: its place on the map picture.
static bool topNeeded(int at, const AWRect &t, uint8_t from) {
  if (t.x0 >= t.x1 || t.y0 >= t.y1) return false;
  if (arrowOn && t.x0 < arrowBox.x1 && t.x1 > arrowBox.x0 && t.y0 < arrowBox.y1 && t.y1 > arrowBox.y0) return true;
  const AWDrawItem &d = drawItems[drawOrder[at]];
  uint8_t c = d.unit, r = (d.key >> 2) - c;
  if (from != FromThings && behindIs(c, r, true)) return true;
  if (rangeOn && (inTiles(c, r, false) || behindIs(c, r, false))) return true;
  while (at--) {
    const AWDrawItem &e = drawItems[drawOrder[at]];
    if (e.pic == AWPic::Top || e.pic == AWPic::Bar) continue;
    bool unit = e.pic >= AWPic::UnitA, cursor = e.pic == AWPic::Cursor;
    if (e.x < t.x1 && e.x + (cursor ? 48 : 24) > t.x0 && e.y - (unit && isPlane(itemKind(e)) ? PlaneLift : 0) < t.y1 && e.y + 24 > t.y0) return true;
  }
  return false;
}
static void drawTop(uint8_t at, int x, int y, uint8_t from) {
  const AWDrawItem &d = drawItems[drawOrder[at]];
  AWRect t = topRect(d, { int16_t(clipX0 + camX), int16_t(clipY0 + camY), int16_t(clipX1 + camX), int16_t(clipY1 + camY), 0 });
  if (!topNeeded(at, t, from)) return;
  uint16_t n = topPiece(d);
  for (uint8_t more = 1; more; n++) {
    if (limited && noRead(n, ReadLimit)) { grow(later, t.x0, t.y0, t.x1, t.y1); return; }   // no time now
    more = cached(n)[4] & 15;
    drawPiece(n, x, y, 0);
  }
}

static void drawUnit(const AWDrawItem &d, int x, int y) {
  uint8_t pic = uint8_t(d.pic), facing = pic >> 4 & 3, which = (pic & 15) - uint8_t(AWPic::UnitA), lift = isPlane(itemKind(d)) ? PlaneLift : 0;
  uint16_t piece = unitPiece(d);
  if (limited && noRead(piece, ReadLimit)) { idleStep[d.unit] |= Missed; return; }
  drawPiece(piece, x, y - lift, (facing == 1 || facing == 2 ? DrawMirror : 0) | (which & 2 && d.unit + 1 != spot ? DrawDone : 0));   // the one a card points at stays bright
  if (lift || (pic & PicFortified)) drawPicture(PicSandbags + (lift != 0), x, y + 15);   // sandbags, or a plane's shadow
}

// Everything in a screen rectangle again. From: the map picture (read from the card), the ground (the map picture is fresh
// there), or only what lies on it (nothing gets uncovered).
uint8_t viewTop = MapTop, viewBottom = HEIGHT;   // the rows of the map on screen. The wipe opens them
static void darken(int y0, int y1) { for (; y0 < y1; y0++) span(y0, 0, WIDTH, 0x77777777u, 0); }   // the colors of the fog
static void redraw(int x0, int y0, int x1, int y1, uint8_t from = FromMap) {
  setClip(x0, max(y0, viewTop), x1, min(y1, viewBottom));
  if (clipX0 >= clipX1 || clipY0 >= clipY1) return;
  if (from == FromMap) fillMap(clipX0, clipY0, clipX1, clipY1);
  if (from != FromThings) drawTiles(0, true, true);   // the fog
  if (rangeOn) {
    if (from != FromThings) drawTiles(0, false, true);
    drawTiles(rangePhase, false, false);   // the outline
  }
  const AWRect all = { clipX0, clipY0, clipX1, clipY1 };
  uint8_t only = 0;   // the second round, on the dark map: this unit alone
again:
  for (int i = 0; i < drawCount; i++) {
    uint8_t n = drawOrder[i];
    AWDrawItem &d = drawItems[n];
    if (only && (d.pic < AWPic::UnitA || d.unit + 1 != only)) continue;
    int x = d.x - camX, y = d.y - camY;
    if (!(d.pic == AWPic::Cursor && arrowOn) && (x >= clipX1 || x + 48 <= clipX0 || y - 20 >= clipY1 || y + 48 <= clipY0)) continue;   // the arrow reaches far from the cursor
    if (d.pic >= AWPic::UnitA) {
      if (x + 24 > clipX0 && y + 24 > clipY0 && y - (isPlane(itemKind(d)) ? PlaneLift : 0) < clipY1) drawUnit(d, x, y);
      continue;
    }
    switch (d.pic) {
      case AWPic::Top:   // over the cursor only where the cursor is: on fog a top is brighter than the ground around it
        if (n >= listCount) setClip(max(all.x0, cursorRect.x0 - camX), max(all.y0, cursorRect.y0 - camY), min(all.x1, cursorRect.x1 - camX), min(all.y1, cursorRect.y1 - camY));
        if (clipX0 < clipX1 && clipY0 < clipY1) drawTop(i, x, y, from);
        setClip(all.x0, all.y0, all.x1, all.y1);
        break;
      case AWPic::Cursor:
        drawPicture(PicCursor, x, y, cursorBlink ? DrawSwap : 0);
        if (arrowOn) drawArrow();   // under the units, over the cursor
        break;
      case AWPic::Mark: drawPicture(PicMarks + d.frame, x, y); break;
      default: break;
    }
  }
  // A hurt unit shows its health at its bottom right, over everything, so a unit in front can not hide it.
  // A building under capture: a bar under its tile's unit, 1 pixel per point left.
  for (int i = 0; i < drawCount; i++) {
    AWDrawItem &d = drawItems[i];
    if (only && (d.pic < AWPic::UnitA || d.unit + 1 != only)) continue;
    uint8_t health = d.frame >> 4;
    int x = d.x - camX, y = d.y - camY;
    if (d.pic == AWPic::Bar) {
      fillRect(x + 13, y + 35, d.frame + 2, 4, Black);
      fillRect(x + 14, y + 36, d.frame, 2, White);
    } else if (d.pic >= AWPic::UnitA && health < 10 && x + 24 > clipX0 && x + 18 < clipX1 && y + 24 > clipY0 && y + 16 < clipY1) drawBadge(x + 18, y + 17, health);
  }
  if (only == spot) return;
  darken(clipY0, clipY1);
  only = spot;
  if (clipX0 < boxed.x1 && clipX1 > boxed.x0 && clipY0 < boxed.y1 && clipY1 > boxed.y0) cardHit = true;
  goto again;
}
static void redraw(const AWRect &r, uint8_t from = FromMap) { if (r.x0 < r.x1) redraw(r.x0 - camX, r.y0 - camY, r.x1 - camX, r.y1 - camY, from); }

static void redrawPart(const AWRect &r, uint8_t from = FromMap) { crowded = true; redraw(r, from); crowded = false; }   // after ready

// All pictures in a rectangle on the map picture are in RAM. Reads the missing ones as far as the limit allows.
static bool ready(const AWRect &r, uint8_t from = FromMap) {
  for (int i = 0; i < drawCount; i++) {
    const AWDrawItem &d = drawItems[drawOrder[i]];
    uint16_t piece;
    AWPicture box = { 0, 1, 0, -PlaneLift, 24, 24 };
    if (d.pic >= AWPic::UnitA) piece = unitPiece(d);
    else if (d.pic == AWPic::Bar) continue;
    else {
      if (d.pic == AWPic::Top) { const AWBox &b = topBoxes[d.frame]; box = { 0, 1, b.x0, b.y0, b.x1, b.y1 }; } else box = pictures[d.pic == AWPic::Mark ? PicMarks + d.frame : PicCursor];
      piece = box.first;
      if (d.pic == AWPic::Top) piece = topPiece(d);
    }
    if (d.x + box.x0 >= r.x1 || d.x + box.x1 <= r.x0 || d.y + box.y0 >= r.y1 || d.y + box.y1 <= r.y0) continue;
    if (d.pic == AWPic::Top && !topNeeded(i, topRect(d, drawOrder[i] < listCount ? r : cursorRect), from)) continue;
    for (; box.count; box.count--, piece++) {
      if (noRead(piece, ReadyLimit)) return false;
      const uint8_t *p = cached(piece);
      if (d.pic == AWPic::Top) box.count = (p[4] & 15) + 1;
    }
  }
  return !arrowOn || drawArrow(&r);
}

// The fog of some tiles changed: the draw list is made again, then the view is drawn again in 8 bands, one per picture.
// The whole view at once takes up to 80 ms.
bool fogChanged, fogDone;   // tiles changed since the last time, and the work on them is done
constexpr uint8_t PartReads = 5;       // a picture starts no further part of a big rectangle after so many card reads
bool rangeShown, arrowShown;   // the picture in the screen buffer has them
constexpr uint8_t IdlePerPicture = 4;   // at most so many units take their next idle step in one picture
constexpr uint8_t IdleReads = 5;        // and none once the picture has read so many blocks
constexpr uint8_t IdleReadsMoving = 2;  // the same while the camera moves, then one unit per picture

// The units' idle steps, 8 steps of 8 pictures. All units want the same step. A few take it in each picture, so the
// card reads for them never pile up. With many different units in view they skip steps instead of slowing the game.
static void idle(bool moving) {
  static uint8_t at, waited;
  int want = pictureCount >> 3 & 7, done = 0;
  for (int i = 0; i < 2 * listCount && done < (moving ? 1 : IdlePerPicture); i++) {   // first the missed units, then the others
    at = (at + 1) % listCount;
    if (i >= listCount && pictureReads >= (moving ? IdleReadsMoving : IdleReads)) return;
    AWDrawItem &d = drawItems[at];
    if (d.pic < AWPic::UnitA) continue;
    if (spot && i >= listCount && d.unit + 1 != spot) continue;   // on the dark map the others stand still
    uint8_t &step = idleStep[d.unit];
    if (i < listCount ? !(step & Missed) : (uint8_t(d.pic) & 15) > uint8_t(AWPic::UnitB) || step == want) continue;
    int top = d.y - (isPlane(itemKind(d)) ? PlaneLift : 0);
    int bottom = step & Missed ? d.y + 24 : top + 24;   // a plane that was not drawn yet: its shadow too
    step = step & Missed ? step & 7 : want;
    int x = d.x - camX, y = top - camY;
    if (x >= WIDTH || x <= -24 || y >= HEIGHT || bottom - camY <= MapTop) continue;
    if (!ready({ d.x, top, d.x + 24, bottom, 0 }) && ++waited < 4) { step |= Missed; at += listCount - 1; return; }   // its pictures come first, the same unit goes on in the next picture
    waited = 0;
    redrawPart({ d.x, top, d.x + 24, bottom, 0 });
    done++;
  }
}

static bool some(const AWRect &r) { return r.x0 < r.x1 && r.y0 < r.y1; }
static void none(AWRect &r) { r.x1 = r.x0; }
static void growView(AWRect &r) { grow(r, camX, camY + MapTop, camX + WIDTH, camY + HEIGHT); }
// The next part of a rectangle: a small one whole, of a big one at most `wide` pixels of a row of the card's 32 x 32 blocks.
// Only what is on screen. False: nothing is left.
static bool isBig(const AWRect &r) { return r.x > r.x0 || r.x1 - r.x0 > 48 || r.y1 - r.y0 > 40; }   // begun as a big one: still one
static int rowEnd(int y) { return ((y + 24) & ~31) + 32 - 24; }
static bool nextPart(AWRect &r, AWRect &p, uint8_t wide, bool split = false) {
  p.y0 = max(r.y0, camY + MapTop);
  if (p.y0 >= rowEnd(r.y0)) r.x = r.x0;   // the camera went past the begun row: nothing of the next one is done
  p.x0 = max(r.x, max(r.x0, camX));
  p.x1 = min(r.x1, camX + WIDTH);
  p.y1 = min(r.y1, camY + HEIGHT);
  if (p.y0 >= p.y1 || max(r.x0, camX) >= p.x1) { none(r); return false; }
  // moving: a small one that takes too many blocks of the map on top of the reads so far goes in parts too
  if (split && pictureReads + (((p.x1 + 47) >> 5) - ((p.x0 + 48) >> 5) + 1) * (((p.y1 + 23) >> 5) - ((p.y0 + 24) >> 5) + 1) <= 6) split = false;
  if (isBig(r) || split) {
    p.y1 = min(p.y1, rowEnd(p.y0));
    if (p.x0 >= p.x1) { r.y0 = p.y1; r.x = r.x0; return nextPart(r, p, wide, split); }
    p.x1 = min(p.x1, ((p.x0 + 48) & ~(min(wide, 32) - 1)) + wide - 48);
  }
  return true;
}
static void partDone(AWRect &r, const AWRect &p) {
  if (r.x <= max(r.x0, camX) && p.x1 >= min(r.x1, camX + WIDTH) && p.y1 >= min(r.y1, camY + HEIGHT)) none(r);
  else { r.x = p.x1; r.y0 = p.y0; }
}
// Draws the next parts of a rectangle, as many as the card reads of this picture allow. A part whose pictures are not all in
// RAM only loads them now, and a later picture draws a smaller part. False: nothing was drawn.
static bool drawParts(AWRect &r, uint8_t &waited, uint8_t wait, bool one) {
  AWRect p;
  bool drew = false;
  while (nextPart(r, p, waited > 1 ? 16 : waited || (one && rangeOn) ? 32 : 64, one) && (!drew || pictureReads < PartReads)) {
    if (!ready(p) && waited < wait) { waited++; return drew; }
    waited = 0;
    partDone(r, p);
    redrawPart(p);
    drew = true;
    if (one) break;
  }
  return drew;
}

#ifdef CHSIM   // C 1 in a script: from now on every picture built in steps is compared with a full redraw of the same moment
bool checking;
uint32_t checked, skipped, wrongPictures, wrongPixels, marching;
// The same for the start screen, the menus and the battle: the picture as it stands against the whole one, from the top down to row y1.
template <class F> static void checkScreen(uint8_t y1, F whole) {
  if (!checking) return;
  static uint8_t steps[GFX_FB_STRIDE * HEIGHT];
  uint8_t r = pictureReads; AWRect o = over;
  AWCount keep = count;
  memcpy(steps, gfx_fb, sizeof steps);
  whole();
  uint32_t wrong = 0;
  for (int i = 0; i < GFX_FB_STRIDE * y1; i++) if (steps[i] != gfx_fb[i]) { if (!wrong++ && getenv("AWWHERE")) fprintf(stderr, "wrong: rows to %d, x %d y %d, %x for %x\n", y1, i % 64 * 2, i / 64, steps[i], gfx_fb[i]); }
  checked++;
  if (wrong) { wrongPictures++; wrongPixels += wrong; }
  memcpy(gfx_fb, steps, sizeof steps);
  pictureReads = r; over = o; count = keep;
  noClip();
}
static void checkPicture() {
  if (!checking) return;
  bool open = some(dirty) || some(dirtyNext) || some(later) || fogChanged || fogDone;   // still work to do
  for (uint8_t i = 0; i < listCount; i++) if (drawItems[i].pic >= AWPic::UnitA && idleStep[drawItems[i].unit] & Missed) open = true;
  if (open) { skipped++; return; }
  static uint8_t steps[GFX_FB_STRIDE * HEIGHT];
  AWRect o = over;
  uint8_t phase = rangePhase, r = pictureReads;
  memcpy(steps, gfx_fb, sizeof steps);
  redraw(0, MapTop, WIDTH, HEIGHT);
  uint32_t wrong = 0;
  for (int y = MapTop; y < HEIGHT; y++) for (int x = 0; x < WIDTH; x++) {
    if (x >= boxed.x0 && x < boxed.x1 && y >= boxed.y0 && y < boxed.y1) continue;   // under a box
    uint8_t a = steps[y * GFX_FB_STRIDE + x / 2] >> (x & 1) * 4 & 15, b = gfx_fb[y * GFX_FB_STRIDE + x / 2] >> (x & 1) * 4 & 15;
    if (a == b) continue;
    if (rangeOn && a + b == White && (a == White || b == White)) marching++;   // the outline marches in parts
    else wrong++;
  }
  checked++;
  if (wrong) { wrongPictures++; wrongPixels += wrong; }
  static int dumped;
  if (wrong >= (getenv("AWMIN") ? atoi(getenv("AWMIN")) : 1) && getenv("AWDUMP") && dumped < 8 && !(checked % (getenv("AWMIN") ? 1 : 9))) {   // the two pictures as PPM side by side
    char name[300]; snprintf(name, sizeof name, "%s-%d.ppm", getenv("AWDUMP"), dumped++);
    FILE *f = fopen(name, "wb"); fprintf(f, "P6 256 128 255\n");
    for (int y = 0; y < 128; y++) for (int x = 0; x < 256; x++) { uint8_t n = (x < 128 ? steps : gfx_fb)[y * 64 + (x & 127) / 2] >> (x & 1) * 4 & 15; uint16_t c = gfx_pal[n]; fputc(c >> 11 << 3, f); fputc((c >> 5 & 63) << 2, f); fputc((c & 31) << 3, f); }
    fclose(f);
  }
  memcpy(gfx_fb, steps, sizeof steps);
  over = o; rangePhase = phase; pictureReads = r;
  noClip();
}
#endif

static void drawMap() {
  sent();
  bool blink = pictureCount * 3 >> 5 & 1;   // black and white swap every 10 to 11 pictures
  if (blink != cursorBlink && !spot) {
    cursorBlink = blink;
    if (cursorOn && cursorShown) grow(dirtyNext, tileX(cursorC, cursorR), tileY(cursorC, cursorR) + 16, tileX(cursorC, cursorR) + 48, tileY(cursorC, cursorR) + 40);
  }
  const AWRect was = over;   // what boxes covered since the last picture. The same box again: nothing to do
  bool bar = drawAll || barChanged || (some(was) && was.y0 < MapTop);
  if (rangeOn != rangeShown || arrowOn != arrowShown) growView(later);
  rangeShown = rangeOn;
  arrowShown = arrowOn;
  int dx = shownX - camX, dy = shownY - camY;   // how far the old picture moves on screen
  uint16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (some(boxed) && !(some(was) && was.x0 <= boxed.x0 && was.y0 <= boxed.y0 && was.x1 >= boxed.x1 && was.y1 >= boxed.y1))   // it is gone, or a smaller one came
    grow(later, boxed.x0 + shownX, boxed.y0 + shownY, boxed.x1 + shownX, boxed.y1 + shownY);
  if (some(was) && (dx || dy)) grow(later, was.x0 + shownX, was.y0 + shownY, was.x1 + shownX, was.y1 + shownY);   // it moved along
  boxed = was;
  shownX = camX;
  shownY = camY;
  if (mapNew || ax > 64 || ay > 64) {
    mapNew = false;
    drawAll = true;
  } else if ((dx || dy) && !drawAll) {
    gfx_scroll(MapTop, HEIGHT - MapTop, dx, dy);
    int top = dy > 0 ? MapTop + dy : MapTop, bottom = dy < 0 ? HEIGHT + dy : HEIGHT;   // the rows that only moved
    limited = true;
    if (dy) redraw(0, dy > 0 ? MapTop : bottom, WIDTH, dy > 0 ? top : HEIGHT);
    if (dx) redraw(dx > 0 ? 0 : WIDTH + dx, top, dx > 0 ? dx : WIDTH, bottom);
    limited = false;
  }
  if (drawAll) {
    redraw(0, MapTop, WIDTH, HEIGHT);
    none(later); none(dirty); none(dirtyNext);
    late = 0;
  } else {
    bool moving = dx || dy;
    // The edge or the draw list was work enough: the moved cursor waits a picture. At most MaxLate pictures.
    bool wait = false, drew = some(dirty);
    if (walking && some(dirty) && (dirty.x1 - dirty.x0 > 64 || dirty.y1 - dirty.y0 > 56)) {   // the walk starts: the arrow goes bit by bit
      grow(later, dirty.x0, dirty.y0, dirty.x1, dirty.y1);
      dirty = cursorRect;
    }
    if (walking && some(dirty)) { redrawPart(dirty); none(dirty); late = 0; }   // a walking unit in one go, never in two halves
    if (some(dirty)) {
      wait = moving && (listMade || (late < MaxLate && pictureReads > 3 && dirty.x == dirty.x0));
      if (wait) late++; else wait = !drawParts(dirty, late, moving ? MaxLate : 4, moving);
    }
    if (!some(dirty) && some(dirtyNext) && !(moving && rangeOn && drew && pictureReads > 5) && ((!(moving && listMade) && ready(dirtyNext, FromThings)) || ++late > MaxLate)) { redrawPart(dirtyNext, FromThings); none(dirtyNext); late = 0; }
    if (rangeOn && !moving && !some(later)) {   // the marching outline: a sixteenth of the view per picture
      static uint8_t at, waited;
      AWRect p = { int16_t(camX + (at & 1) * 64), int16_t(camY + MapTop + (at >> 1 & 7) * 16), 0, 0, 0 };
      p.x1 = p.x0 + 64;
      p.y1 = p.y0 + 16;
      if (ready(p, FromThings) || ++waited > 3) {   // else it goes on in the next picture
        waited = 0;
        rangePhase = at++ >> 2;
        redrawPart(p, FromThings);
      }
    }
    if (listMade || wait || (moving && (rangeOn ? drew || pictureReads > 3 : pictureReads >= (walking ? 10 : PartReads)))) ;   // work enough
    else if (some(later) && !(moving && !walking && pictureCount & 1)) {   // moving: in turn with the units
      static uint8_t waited;
      if (pictureReads < (walking ? 10 : PartReads)) drawParts(later, waited, walking ? 1 : 4, moving && !walking);
    } else idle(moving);
  }
  noClip();
#ifdef CHSIM
  checkPicture();
#endif
  if (bar) drawTopBar();
  drawAll = listMade = barChanged = false;
  over = { 0, HEIGHT, 0, HEIGHT };
}

// The wipe opens the map: `shift` rows at the top and the bottom are still black. Draws the rows that came free.
static void openMap(uint8_t shift) {
  sent();
  static uint8_t shown = HEIGHT / 2;
  uint8_t top = max(shift, MapTop);
  if (shown == HEIGHT / 2) none(later);
  shownX = camX;
  shownY = camY;
  limited = true;
  redraw(0, top, WIDTH, shown);
  redraw(0, HEIGHT - shown, WIDTH, HEIGHT - shift);
  limited = false;
  noClip();
  if (!shift) {   // open
    drawTopBar();
    mapNew = drawAll = listMade = false;
    none(dirty); none(dirtyNext); none(boxed);   // later: the tops that did not make it
  }
  shown = shift ? shift : HEIGHT / 2;
}

// Once per picture: the D-pad pans the camera freely, the cursor is the tile under the screen center.
// 2 pixels per picture, 4 while A is held (as in Arduwars 1.1).
static void panCamera() {
  uint8_t b = buttonsNow;   // the buttons as this picture read them
  int8_t speed = b & A_BUTTON ? 4 : 2;
  if (b & (LEFT_BUTTON | RIGHT_BUTTON)) { camX += b & RIGHT_BUTTON ? speed : -speed; speed >>= 1; }   // a diagonal runs 2 across, 1 down: along the tile edges, about as fast as straight
  if (b & (UP_BUTTON | DOWN_BUTTON)) camY += b & DOWN_BUTTON ? speed : -speed;
}

static __attribute__((noinline)) int clampTo(int v, int top) { return v < 0 ? 0 : v > top ? top : v; }

// Once per picture, after the camera moved: blocks, cursor and draw list.
static void updateMapView() {
  int span = (mapW + mapH) * 12;
  // One tile past the map on every side, so the screen center reaches the corner tiles (the strips on the card hold the black around the map).
  camX = clampTo(camX + 48, 2 * span - WIDTH + 96) - 48;
  camY = clampTo(camY + 24, span + 72 - HEIGHT) - 24;
  uint8_t lastC = cursorC, lastR = cursorR;
  bool wasOn = cursorOn;
  findCursor();
  // The units' part of the draw list only when the camera left its area or units changed.
  if (mapChanged) { prepareTopBar(); barChanged = true; }   // whatever the bar shows changes together with the map
  if (mapChanged || fogDone) growView(later);
  if (mapChanged || fogDone || uint16_t(camX - winX0) > 2 * ListMargin || uint16_t(camY - winY0) > 2 * ListMargin) {
    prepareList();
    prepareCursor();
  } else if (walking || cursorC != lastC || cursorR != lastR || cursorOn != wasOn) prepareCursor();
  mapChanged = fogDone = false;
}

// Units or owners changed: the draw list is made again now.
static void refreshMap() {
  mapChanged = true;
  updateMapView();
}
