#pragma once
// The isometric map view: camera, cursor and drawing.
//
// Projection: tile (c, r) has its 48x48 picture at x = (c-r)*24 + originX, y = (c+r)*12 on the map picture.
// Its ground diamond: top corner at (24, 16), center (24, 28), bottom corner (24, 40) in the picture.
// The terrain and the buildings of a map are one picture on the SD card (tools/dxcard.py). On it lie, from the back to the front: owner marks, the cursor
// and the units (MapDraw.h).

// What the screen shows (enter in Turn.h).
enum class AWScene : uint8_t { Map, Black, Battle, Story, Menu, Title, Tiles, Picker, Roll };   // Menu: the results, Roll: the end credits
AWScene scene;
static void glints(bool on);
// The picture is sent: from here on it may be drawn into.
static __attribute__((noinline)) void sent() {
  gfx_wait();
#ifdef CHSIM
  barIn(false);
#endif
  glints(false);
}

struct AWBld { uint8_t c, r, kind; };   // in the pool behind the tiles, back to front. kind: + 16 * the number of its picture
static const AWBld *mapBlds;
#define mapW mapHdr.w
#define mapH mapHdr.h
#define buildingCount mapHdr.count
int originX;
int shownX, shownY;   // the camera of the picture in the screen buffer

int camX, camY;       // map picture pixel at the top left of the screen
uint8_t cursorC, cursorR;   // the tile under the screen center
bool cursorOn;              // false when the screen center is off the map
uint8_t pictureCount;     // counts pictures, for the marching outline of the range
uint8_t cloudsBack;       // 14: the clouds over the map are on their way back, else 0: changes each time the count starts anew
uint8_t viewer;           // the side whose view the screen shows: whose turn it is, the human's in 1 PLAYER

// The selected unit on its walk: drawn at a pixel position instead of its tile, in the cursor's part
// of the draw list.
uint8_t walkC, walkR;                       // the tile it walks into
int walkX, walkY;                       // its picture on the map picture

// In Turn.h: the letters.
extern uint8_t printY;
static void printChar(char c);
constexpr uint8_t CenterY = 69;   // the cursor's row: a little under the middle, for the strips of the top bar

// In Rules.h: the selected unit, and the move range and the movement arrow, drawn under the units.
extern uint8_t selUnit;
// Unit i of a side, and the selected unit. Shared calls: the lookup is long on this chip.
static __attribute__((noinline)) AWUnit &unitOf(int side, int i) {
  if (side) i += MaxUnits;
  return match.units[0][i];
}
static AWUnit &selected() { return unitOf(selSide, selUnit); }
// The other side's units.
static AWUnit &enemy(int i) { return unitOf(selSide ^ 1, i); }
// The owner of building i: 0 nobody, 1 player 1, 2 player 2.
static __attribute__((noinline)) uint8_t ownerOf(int i) { return match.buildings[i].owner; }
static __attribute__((noinline)) uint8_t enemyCount() { return match.unitCount[selSide ^ 1]; }
static bool inRange(uint8_t c, uint8_t r);
static bool zoneOn();
static bool inZone(int c, int r);
static void drawArrow();

uint8_t spot;                      // a card is open (openCard): the map is dark but for this unit + 1, NoUnit for none, 0 no card
constexpr uint8_t NoUnit = 255;
bool cardHit;                      // the card changed its shape: the map under it is drawn again
bool drawAll;                      // draw the whole view again
uint8_t flash;                     // this unit + 1 is all white (mapHit), CrackFlash + i: cracked wall i
constexpr uint8_t CrackFlash = 2 * MaxUnits + 1;
static bool wiping;                // the map opens or closes, or a leader slides in with other colors: without the top bar

// Big-endian reads from the card's data.
static uint16_t card16() { uint16_t v = cardByte() << 8; return v | cardByte(); }
static uint32_t card24() { uint32_t v = uint32_t(card16()) << 8; return v | cardByte(); }

// One byte of the card's data at an address.
__attribute__((noinline)) uint8_t cardPeek(uint32_t at) {
  cardSeek(at);
  return cardByte();
}

#include "Fog.h"

// Carrying (new in Arduwars FX): the Assist and the AIRLIFT hold 1 foot unit each.
// A unit inside keeps its carrier's tile and has its bit in match.cargo: it is not drawn, selected or attacked.
static __attribute__((noinline)) bool inside(int side, int i) {
  if (side) i += MaxUnits;   // player 2's bits follow player 1's
  return bitAt(match.cargo[0], i);
}
static bool capacity(uint8_t kind) { return kind == Assist || kind == Airlift || kind == Lander; }
static bool isPlane(int kind) { return unsigned(kind - FirstPlane) < FirstShip - FirstPlane; }
// Planes fly (new in Arduwars FX): drawn this many pixels higher, their shadow (sandbags frame 1) on their tile.
// Their health number and crate stay on the ground (32 bytes instead of 112, user 2026-11-30).
constexpr uint8_t PlaneLift = 14;
static __attribute__((noinline)) int planeLift(int kind) { return isPlane(kind) ? PlaneLift : 0; }
// The first unit of a side from unit `from` on that stands on (c, r), 255 for none. from + InCarrier: that is inside the carrier there.
constexpr uint8_t InCarrier = 0x80;
static __attribute__((noinline)) uint8_t findUnit(uint8_t side, uint8_t c, uint8_t r, int from) {
  bool in = from & InCarrier;
  for (from &= InCarrier - 1; from < match.unitCount[side]; from++) {
    AWUnit &u = unitOf(side, from);
    uint8_t uc = u.c, ur = u.r;
    if (uc == c && ur == r && inside(side, from) == in) return from;
  }
  return 255;
}
static __attribute__((noinline)) uint8_t cargoAt(uint8_t side, uint8_t c, uint8_t r, int from) { return findUnit(side, c, r, from | InCarrier); }
// A unit of a side is inside the carrier on (c, r).
static __attribute__((noinline)) bool loadOf(uint8_t side, uint8_t c, uint8_t r) { return cargoAt(side, c, r, 0) != 255; }

// The map's byte of tile (c, r): terrain in the low 3 bits, 8 for a bridge, 16 for a building (loadMap), 32 for a cracked or destroyed wall.
static __attribute__((noinline)) int gridAt(int c, int r) { return pool[r * mapW + c]; }
// Cracked wall i: its column, then its row, + 128 when it runs along the rows. They are the last of the map's bytes.
static __attribute__((noinline)) const uint8_t *crackAt(int i) { return pool + mapHdr.bytes - 2 * (mapHdr.cracks - i); }
// The tiles of the cracked walls as the match has them: a wall (7), or what is left of one, a forest for the rules.
static __attribute__((noinline)) void setCracks() {
  for (int i = 0; i < mapHdr.cracks; i++) { const uint8_t *p = crackAt(i); pool[(p[1] & 31) * mapW + p[0]] = kept.broken >> i & 1 ? 32 + 1 : 32 + 7; }
}
// A unit on a bridge stands on its deck, 5 pixels up (user, 2026-11-29). On a hill 4 up, on a mountain 9 (user, 2026-12-01).
static __attribute__((noinline)) int liftAt(int c, int r) {
  int g = gridAt(c, r) & 15;
  return g & 8 ? 5 : 0x4000900 >> g * 4 & 15;
}
static __attribute__((noinline)) int tileX(int c, int r) { return (c - r) * 24 + originX; }
static int tileY(int c, int r) { return (c + r) * 12; }

// Where a unit stands on the map picture: its picture's place, a plane's ground.
static __attribute__((noinline)) int unitX(const AWUnit &u) { return tileX(u.c, u.r) + 12; }
static __attribute__((noinline)) int unitY(const AWUnit &u) { return tileY(u.c, u.r) + 10 - liftAt(u.c, u.r); }

static __attribute__((noinline)) int unitTop(const AWUnit &u) { return unitY(u) - planeLift(u.kind()); }   // its picture's place, a plane in the air
// The camera that puts tile (c, r) in the middle of the map's part of the screen.
static int centerX(uint8_t c, uint8_t r) { return tileX(c, r) + 24 - WIDTH / 2; }
static int centerY(uint8_t c, uint8_t r) { return tileY(c, r) + 28 - CenterY; }
static void centerOn(uint8_t c, uint8_t r) {
  camX = centerX(c, r);
  camY = centerY(c, r);
}

// Rows of a picture on the card (blocks from StripBlock + n on) into the clip rectangle's rows: 128 columns, 8 rows a block, or 64 columns, 16 rows a block.
static __attribute__((noinline)) void rowsAt(uint32_t n, int y, int h, int x, int wide) {   // blocks from n on, `wide` bytes a row. Only inside the clip's rows
  AWPicture picture;
  const int bytes = min(wide, (clipX1 >> 1) - x);
  h = min(h, clipY1 - y);
  for (int j = max(0, clipY0 - y); j < h; j++) {
    uint8_t *to = gfx_fb + (y + j) * GFX_FB_STRIDE + x;
    const uint32_t block = n + j * wide / 512;
    if (bytes == GFX_FB_STRIDE && !(j & 7) && j + 8 <= h) { unpackBlock(block, to); j += 7; }   // 8 whole rows of the screen
    else memcpy(to, picture.block(block) + j * wide % 512, bytes);
  }
}
static void screenRows(uint32_t n, int x, int w) { rowsAt(StripBlock + n, 0, HEIGHT, x >> 1, w >> 1); }

bool aimOn;   // aiming (aimFirst in Orders.h): the cursor stands on the chosen enemy's tile, not under the middle of the screen
static void findCursor() {
  if (aimOn) return;
  // Screen center to tile: undo the projection, relative to the top corner of tile (0, 0).
  int dx = camX + WIDTH / 2 - (originX + 24);
  int dy = camY + CenterY - 16;
  unsigned a = 2 * dy + dx, b = 2 * dy - dx, ca = a / 48, cb = b / 48;   // off the map to the left or top: a huge number
  cursorOn = ca < mapW && cb < mapH;
  cursorC = ca;
  cursorR = cb;
}

// The next n bytes from the card's data.
static void cardBytes(uint8_t *to, int n) {
  for (; n; n--) *to++ = cardByte();
}

static void loadMap(uint8_t index) {
  clearCache(0);
  cardSeek(mapList + 1 + index * 3);
  cardSeek(card24());
  cardBytes((uint8_t *)&mapHdr, sizeof mapHdr);
  const int bytes = mapHdr.bytes;
  // Baked by tools/dxcard.py, copied as they are: AWMatch from money to the units (the map's money, each side's first view on its HQ, the unit counts,
  // the start units), then the start owners and capture points.
  cardBytes((uint8_t *)match.money, offsetof(AWMatch, cargo) - offsetof(AWMatch, money));
  cardBytes((uint8_t *)match.buildings, buildingCount);
  cardBytes(match.goal, sizeof(match.goal));
  cardBytes((uint8_t *)&match.goalLine, sizeof(match.goalLine));   // the map's win condition and its line
  // The rest is looked up all the time: it stays in RAM. The cache uses the end of the pool meanwhile.
  uint16_t bits = mapH * (MaxMapSize / 8);   // the fog, only the map's rows
  fogBits = pool + bytes;
  clearCache(bytes + bits);
  cardBytes(pool, bytes);
  memset(fogBits, 0, bits);
  mapBlds = (const AWBld *)(pool + mapW * mapH);
  for (int i = 0; i < buildingCount; i++) pool[mapBlds[i].r * mapW + mapBlds[i].c] |= 16;
  originX = (mapH - 1) * 24;
  barDrawn = false;
  drawAll = true;
  match.map = index;
}

// The building on tile (c, r): its index, 255 for none.
static __attribute__((noinline)) int bldAt(int c, int r) {
  for (int i = 0; i < buildingCount; i++) if (mapBlds[i].c == c && mapBlds[i].r == r) return i;
  return 255;
}

// ---- The sea ----

// Sun glints 4 pixels wide that come and go from right to left, a step every 8 pictures: one per 48 columns on every other row. They are
// put into the finished picture before it is sent and taken out after it, so nothing else knows them. A map picture made fresh covers them anyway.
// A glint shows where 4 pixels in a row are open sea (color 13).
static uint8_t lit[12];   // a bit for each that shows
static void litGone() { memset(lit, 0, sizeof lit); }
static __attribute__((noinline)) void glints(bool on) {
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
  if (!on) litGone();
}

static bool some(const AWRect &r) { return r.x0 < r.x1 && r.y0 < r.y1; }
static void none(AWRect &r) { r.x1 = r.x0; }

#ifdef CHSIM   // C 1 in a script: from now on every picture built in steps is compared with a full redraw of the same moment. The match map has no steps
bool checking;
uint32_t checked, wrongPictures, wrongPixels;
// The start screen, the menus, the story and the battle: the picture as it stands against the whole one, from the top down to row y1.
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
#endif

#include "MapDraw.h"

// Once per picture: the D-pad pans the camera freely, the cursor is the tile under the screen center.
// 2 pixels per picture, 4 while A is held (as in Arduwars 1.1).
static void panCamera() {
  uint8_t b = buttonsNow;   // the buttons as this picture read them
  int8_t speed = b & A_BUTTON ? 4 : 2;
  if (b & (LEFT_BUTTON | RIGHT_BUTTON)) { camX += b & RIGHT_BUTTON ? speed : -speed; speed >>= 1; }   // a diagonal runs 2 across, 1 down: along the tile edges, about as fast as straight
  if (b & (UP_BUTTON | DOWN_BUTTON)) camY += b & DOWN_BUTTON ? speed : -speed;
}

// Once per picture, after the camera moved: the cursor.
static void updateMapView() {
  int span = (mapW + mapH) * 12;
  // Past the map on every side, so that every tile can come under the cursor (the slabs on the card hold the black around the map).
  camX = within(camX, -48, 2 * span - WIDTH + 48);
  camY = within(camY, 28 - CenterY, span + 4 - CenterY);
  findCursor();
}

// Units or owners changed.
static void refreshMap() {
  barDrawn = false;
  updateMapView();
}
