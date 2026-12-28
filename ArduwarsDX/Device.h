#pragma once
// The CHGame under the game: the SD card and its cache, drawing into the 16 color screen, buttons, sound, save.
//
// The screen buffer holds 4 bits a pixel and all 4 show: 16 colors. There is no clean copy of the map in it: every picture of it is made fresh (MapDraw.h).
// The colors are 8 pairs: 8 + n is the normal color, n the same color in the fog. So darkening is clearing bit 3.
//
// The card shares its wires with the screen: it is read only while no picture is being sent (gfx_wait).
// A block (512 bytes) takes about 1 ms. It lands in CHGfx's send buffer, which is free then, and the part
// that is needed moves into a slot of the cache.
#include <CHGame.h>
#include <SdSpi.h>
#include <string.h>
#ifdef CHSIM
#include <stdio.h>
#include <stdlib.h>
#endif
#include "card.h"
// The two big arrays go behind all other variables: those then lie within the 4 KB that one instruction reaches (700 bytes of program).
#ifdef CHSIM
#define AW_LAST
#else
#define AW_LAST __attribute__((section(".gnu.linkonce.b.last")))   // a name the linker file puts last
#endif
#include "Bar.h"
#ifndef CHSIM   // our own screen driver under the library's names: the library's stays out of the program
#define gfx_fb awFb
#define gfx_pal awPal
#define gfx_wait gfxWait
#define gfx_chunkScratch awScratch
#define gfx_flushAsync screenOut
#define gfx_flush awFlush
#define gfx_setPalette awSetPalette
#include "Chip.h"
#else
#define rowsOut gfx_chunkScratch()
#endif
#undef max
#undef min
#define max(a, b) ({ auto a_ = (a); auto b_ = (b); a_ > b_ ? a_ : b_; })   // as on the Arduboy: mixed int types
#define min(a, b) ({ auto c_ = (a); auto d_ = (b); c_ < d_ ? c_ : d_; })
static __attribute__((noinline)) int within(int v, int low, int top) { if (v < low) v = low; return v > top ? top : v; }
constexpr uint8_t WIDTH = 128, HEIGHT = 128;
constexpr uint8_t PicturesPerSecond = 50;

// ---- Counters, only in the simulator: it does not time the card or the drawing ----
#ifdef CHSIM
struct AWCount { uint32_t reads, map, restored, spans, pieces, pixels; } count;
#define COUNT(what, n) count.what += (n)
#else
#define COUNT(what, n)
#endif

// ---- The card ----

constexpr uint8_t MaxSlots = 24, NoSlot = 255;
constexpr uint16_t PoolSize = 4400;     // the map in play in front (at most 1206 bytes), then the cache. From the end on down the list of what the view shows (AWThing in MapDraw.h)
alignas(4) AW_LAST uint8_t pool[PoolSize];
uint16_t slotTag[MaxSlots], slotUsed[MaxSlots], slotClock;
bool crowded;   // the start screen needs more windows than there is room for: a new one takes the place of the one used last, not of the one used the longest time ago (the next one needed)
#ifndef CHSIM   // the simulator does not read tools/game.py, and has RAM enough
static_assert(GFX_CHUNK_ROWS == 1, "build with tools/game.py: the RAM is counted for it");
#endif
// DataTag + n: 128 bytes of the data part. LookTag + n: a unit's picture. SmallTag + n: a small thing on the map (SmallBlocks in tools/dxcard.py).
// ArrowTag: the pieces the arrow needs now. Else a piece number.
constexpr uint16_t NoTag = 0xFFFF, DataTag = 0x8000, LookTag = 0x4000, SmallTag = 0x3F80, ArrowTag = SmallTag - 1;
enum : uint8_t { SmallMarks = 2, SmallBags = 7, SmallHealth = 8, SmallUnder = 18 };   // 0, 1: the cursor's halves. Marks: the owners' flags, the escort's star, the crate, the arrow over a unit. SmallHealth + 1 to 9: the badges. SmallUnder: the cursor on each building
constexpr uint8_t WindowSize = 128;

#include "CardFile.h"
uint8_t cardRunCount;
// The start of a map's record, as tools/dxcard.py packs it: size in tiles, the building count, how many more steps its clouds have (0: no clouds), the map
// picture's first list (openRows in MapDraw.h), the address of the AI's route maps, the bytes that stay in RAM.
struct AWMapHeader { uint8_t w, h, count, fogs; uint32_t slabs, routes; uint16_t bytes; uint8_t cracks; } mapHdr;   // cracks: how many cracked walls
#define mapRoutes mapHdr.routes
uint32_t scratchBlock = NoBlock;        // the card block in the scratch buffer
uint8_t pictureReads;                   // blocks read for this picture

static void cardError();                // below: tells it on screen

// The scratch buffer, one card block. Drops the block in it.
static uint8_t *scratch() {
  gfx_wait();
  scratchBlock = NoBlock;
  return (uint8_t *)gfx_chunkScratch();
}
// Reads block n of the card file into the scratch buffer.
static __attribute__((noinline)) const uint8_t *readBlock(uint32_t n) {
  uint8_t *b = scratch();
  while (!cardRunCount || !cardRead(n, cardRunCount, b)) {
    cardRunCount = cardOpen(b);
    if (!cardRunCount) { cardError(); b = scratch(); }
  }
  COUNT(reads, 1);
  pictureReads++;
  scratchBlock = n;
  return b;
}
// Block n of the card file, in the scratch buffer until the next picture is sent. Asked for all the time: a block that is there already
// must not cost the work of a read's start (its saved registers), so the read is a function of its own.
static __attribute__((noinline)) const uint8_t *cardBlock(uint32_t n) { return n == scratchBlock ? (uint8_t *)gfx_chunkScratch() : readBlock(n); }

#include "Rooms.h"

// The cache: things of any size one behind the other, from byte poolFrom of the pool on. A slot is one of them.
static uint16_t slotAt[MaxSlots], slotSize[MaxSlots], poolFrom, poolEnd, poolTop = PoolSize - 16;   // poolTop: where the list begins, one entry at least
static uint8_t *slotData(int s) { return pool + slotAt[s]; }
static void clearCache(int from) {   // all slots empty
  poolFrom = poolEnd = (from + 3) & ~3;
  memset(slotTag, 0xFF, sizeof(slotTag));
}
static __attribute__((noinline)) int findSlot(int tag) {
  for (int i = 0; i < MaxSlots; i++) if (slotTag[i] == tag) return i;
  return NoSlot;
}
static __attribute__((noinline)) int findLook(int look) {   // a unit's picture, in any of its 8 steps
  for (int i = 0; i < MaxSlots; i++) if ((slotTag[i] & ~7) == look) return i;
  return NoSlot;
}
static __attribute__((noinline)) void dropSlot(int s) {   // the ones behind it move up
  const int at = slotAt[s], n = slotSize[s];
  poolEnd -= n;
  memcpy(pool + at, pool + at + n, poolEnd - at);
  slotTag[s] = NoTag;
  for (int i = 0; i < MaxSlots; i++) if (slotTag[i] != NoTag && slotAt[i] > at) slotAt[i] -= n;
}
static int arrowPack(uint8_t *to);   // Rules.h
constexpr int ArrowRoom = 600;       // the most it takes
// An empty slot and n bytes of room. The ones used the longest time ago go, but none of time `now`. NoSlot: no room.
static __attribute__((noinline)) int makeRoom(int n, uint16_t now) {
  while (true) {
    int s = NoSlot, old = -1, most = 0;
    for (int i = 0; i < MaxSlots; i++) {
      if (slotTag[i] == NoTag) { s = i; continue; }
      if (slotUsed[i] == now) continue;
      const uint16_t age = slotClock - slotUsed[i];
      if (old < 0 || (crowded ? age < most : age > most)) { old = i; most = age; }
    }
    if (s != NoSlot && poolEnd + n <= poolTop) return s;
    if (old < 0) return NoSlot;
    dropSlot(old);
  }
}
// Brings a thing in. NoSlot: no room.
static __attribute__((noinline)) int bring(int tag, uint16_t now) {
  const uint8_t *from = 0;
  int n, at = 0;
  if (tag & DataTag) { from = cardBlock((tag & 0x7FFF) >> 2) + (tag & 3) * WindowSize; n = WindowSize; }
  else if (tag & LookTag) { from = cardBlock(StripBlock + LookBlocks + (tag & 0x3FF)); n = *(const uint16_t *)(from + 510); }
  else if (tag >= SmallTag) { const uint16_t *places = (const uint16_t *)cardBlock(StripBlock + SmallBlocks) + tag - SmallTag; at = places[0]; n = places[1] - at; }
  else if (tag == ArrowTag) n = ArrowRoom;
  else { from = cardBlock(PieceBlock + (tag >> 1)) + (tag & 1) * 256; n = 8 + from[0] * from[1] * 3; }
  n = (n + 3) & ~3;
  const int s = makeRoom(n, now);
  if (s == NoSlot) return s;
  uint8_t *to = pool + poolEnd;
  if (from) memcpy(to, from, n);
  else if (tag == ArrowTag) n = (arrowPack(to) + 3) & ~3;
  else for (int i = 0; i < n; i++, at++) to[i] = cardBlock(StripBlock + SmallBlocks + at / 512)[at % 512];
  slotAt[s] = poolEnd;
  slotSize[s] = n;
  slotTag[s] = tag;
  slotUsed[s] = now;
  poolEnd += n;
  return s;
}
// A thing, from its slot or the card. Stays valid until the next call.
static __attribute__((noinline)) const uint8_t *cached(int tag) {
  static uint8_t last;   // texts ask for the same slot again and again
  int s = slotTag[last] == tag ? last : findSlot(tag);
  if (s == NoSlot) s = bring(tag, slotClock + 1);
  slotUsed[s] = ++slotClock;
  last = s;
  return slotData(s);
}

// The pictures and colors from block PackFrom on lie packed on the card, every block for itself (tools/pack.cpp). PackList says where each begins.
ROOM(always, unpackSteps) static void unpackSteps(const uint8_t *from, uint8_t *to) {
  const uint8_t *const last = (uint8_t *)rowsOut + 511, *const end = to + 512;
  do {
    if (from >= last) from = cardBlock(scratchBlock + 1);   // no step goes on in the next block
    int k = *from++;
    const uint8_t *s = from;
    if (k < 128) from += ++k;
    else { s = to - ((k & 1) << 8 | *from++) - 1; k = (k >> 1 & 63) + 3; }
    const uint8_t *const stop = to + k;
    do { const uint8_t v = *s++; *to++ = v; } while (to != stop);
  } while (to != end);
}
static __attribute__((noinline)) void unpackBlock(uint32_t n, uint8_t *to) {
  n -= PackFrom;
  const uint32_t at = ((const uint32_t *)cached(DataTag | (PackList + n / 32)))[n % 32];
  unpackSteps(cardBlock(at >> 9) + (at & 511), to);
}
// The block of such a picture that is in use, one for all. It lies behind all variables, where the stack ends: the stack never comes that far.
#ifdef CHSIM
alignas(4) static uint8_t _end[512];
#else
extern "C" uint8_t _end[];
#endif
static uint32_t roomBlock;
static __attribute__((noinline)) const uint8_t *pictureBlock(uint32_t n) { if (n != roomBlock) unpackBlock(roomBlock = n, _end); return _end; }
struct AWPicture { static const uint8_t *block(uint32_t n) { return pictureBlock(n); } };

// Reading the data part byte by byte: cardSeek, then cardByte.
static uint32_t cardAt;  // the next byte
static void cardSeek(uint32_t a) { cardAt = a; }
static __attribute__((noinline)) uint8_t cardByte() {
  uint32_t a = cardAt++;
  return cached(DataTag | a / WindowSize)[a % WindowSize];
}

// ---- Drawing ----

int clipX0, clipY0, clipX1 = WIDTH, clipY1 = HEIGHT;   // nothing is drawn outside
struct AWRect { int x0, y0, x1, y1, x; };   // x: a big one is drawn in parts, its first row is done up to here
AWRect over;             // what a list covered of a menu: drawMenu repairs it

static void grow(AWRect &a, int x0, int y0, int x1, int y1) {
  if (a.x0 >= a.x1) { a = { x0, y0, x1, y1, x0 }; return; }
  if (x0 < a.x0) a.x0 = x0;
  if (y0 < a.y0) a.y0 = y0;
  if (x1 > a.x1) a.x1 = x1;
  if (y1 > a.y1) a.y1 = y1;
  a.x = a.x0;
}
static __attribute__((noinline)) void setClip(int x0, int y0, int x1, int y1) {
  clipX0 = max(x0, 0);
  clipY0 = max(y0, 0);
  clipX1 = min(x1, WIDTH);
  clipY1 = min(y1, HEIGHT);
}
// Any of the rectangle is inside the clip rectangle.
static __attribute__((noinline)) bool inClip(int x0, int y0, int x1, int y1) { return x0 < clipX1 && x1 > clipX0 && y0 < clipY1 && y1 > clipY0; }
static void noClip() { setClip(0, 0, WIDTH, HEIGHT); }

// Row y from x0 up to x1: every pixel becomes (pixel & keep) | set. keep and set hold
// 8 pixels, the first of an 8 pixel word in the low 4 bits. The boxes are made of it. Darkened grass is the dark pine.
static __attribute__((noinline)) void rowSpan(int y, int x0, int x1, uint32_t keep, uint32_t set) {
  uint32_t *w = (uint32_t *)(gfx_fb + y * GFX_FB_STRIDE) + (x0 >> 3), *last = (uint32_t *)(gfx_fb + y * GFX_FB_STRIDE) + ((x1 - 1) >> 3);
  uint32_t m = 0xFFFFFFFFu << (x0 & 7) * 4, end = 0xFFFFFFFFu >> (7 - ((x1 - 1) & 7)) * 4;
  for (;; m = 0xFFFFFFFFu) {
    if (w == last) m &= end;
    const uint32_t v = *w, grass = v >> 3 & v >> 1 & ~(v | v >> 2) & keep & 0x11111111u;   // number 10 turns into 3, not 2: that one is for the accents
    *w = (v & (keep | ~m)) | ((set | grass) & m);
    if (w++ == last) return;
  }
}
static __attribute__((noinline)) void span(int y, int x0, int x1, uint32_t keep, uint32_t set) {
  if (y < clipY0 || y >= clipY1) return;
  if (x0 < clipX0) x0 = clipX0;
  if (x1 > clipX1) x1 = clipX1;
  if (x0 >= x1) return;
  COUNT(spans, 1);
  rowSpan(y, x0, x1, keep, set);
}
enum : uint8_t { DrawMirror = 1, DrawDone = 2 };   // how a piece is drawn, bits: mirrored in a box 24 wide, in the dark colors
// Rows of a piece (tools/dxcard.py) at screen x, y, a cell of 8 pixels at a time: a word of the screen buffer holds 8.
// The clip rectangle comes as numbers: they are cheaper.
static __attribute__((noinline)) void pieceRows(const uint8_t *p, int x, int y, int how, int cx0, int cy0, int cx1, int cy1) {
  int wide = p[0], rows = p[1], ox = int8_t(p[2]), left = how & DrawMirror ? x + 16 - ox : x + ox, step = how & DrawMirror ? -8 : 8;
  uint32_t colors = *(const uint32_t *)(p + 4);
  if (how & DrawDone) colors &= 0x77777777u;
  y += int8_t(p[3]);
  p += 8;
  if (y < cy0) { p += (cy0 - y) * wide * 3; rows -= cy0 - y; y = cy0; }
  if (rows > cy1 - y) rows = cy1 - y;
  int d = how & DrawMirror ? -4 : 4;
  for (; rows > 0; rows--, y++) {
    uint32_t *row = (uint32_t *)(gfx_fb + y * GFX_FB_STRIDE);
    int lo = left;
    for (int b = wide; b; b--, lo += step, p += 3) {
      uint32_t m = p[0] | p[1] << 8 | p[2] << 16;
      if (!m || lo >= cx1 || lo + 8 <= cx0) continue;
      uint32_t lit = 0, v = 0;
      for (int s = how & DrawMirror ? 28 : 0; m; m >>= 3, s += d) {
        uint32_t n = m & 7;
        if (!n) continue;
        lit |= 15u << s;
        v |= (colors >> n * 4 & 15) << s;
      }
      if (lo < cx0) lit &= ~0u << (cx0 - lo) * 4;
      if (lo + 8 > cx1) lit &= ~0u >> (lo + 8 - cx1) * 4;
      uint32_t s = (lo & 7) * 4, *w = row + (lo >> 3);
      uint32_t part = lit << s;
      if (part) *w = (*w & ~part) | (v << s & part);
      if (!s) continue;
      part = lit >> (32 - s);
      if (part) w[1] = (w[1] & ~part) | (v >> (32 - s) & part);
    }
  }
}
// Draws a piece. Returns how many pieces of its picture follow it.
static __attribute__((noinline)) int drawPiece(int piece, int x, int y, int how) {
  const uint8_t *p = cached(piece);
  COUNT(pieces, 1);
  COUNT(pixels, p[0] * 8 * p[1]);
  pieceRows(p, x, y, how, clipX0, clipY0, clipX1, clipY1);
  return p[4] & 15;
}
enum : uint8_t { Black = 0, Dark = 8, Light = 1, White = 9 };   // palette numbers (standin_colors.py)
static __attribute__((noinline)) void fillRect(int x, int y, int w, int h, uint8_t gray) {
  grow(over, x, y, x + w, y + h);
  if (y < BarH) barDrawn = false;
  for (int r = y; r < y + h; r++) span(r, x, x + w, 0, gray * 0x11111111u);
}

// ---- Buttons and pictures ----

uint8_t buttonsNow, buttonsBefore;
static __attribute__((noinline)) bool justPressed(int b) { return buttonsNow & ~buttonsBefore & b; }

#ifdef CHSIM
static void soundPicture();   // Music.h
#endif
#ifdef CHSIM   // the library's driver knows no wipe and no lines at the sides: they go into the buffer until the picture is sent
static void barIn(bool on) {
  static uint8_t under[HEIGHT * GFX_FB_STRIDE];
  static bool in;
  if (!on && in) memcpy(gfx_fb, under, sizeof under);
  in = on && (shut || lineSide);
  if (!in) return;
  memcpy(under, gfx_fb, sizeof under);
  for (int y = 0; y < HEIGHT; y++) if (y < shut || y >= HEIGHT - shut) memset(gfx_fb + y * GFX_FB_STRIDE, 0, GFX_FB_STRIDE);
  for (int y = 0; y < HEIGHT; y++) if (lineRow(y)) sideLines(y, (uint32_t *)(gfx_fb + y * GFX_FB_STRIDE));
}
#endif
// Sends the picture and returns at the start of the next one: the game thinks while it is on the wire.
static void sendPicture() {
#ifdef CHSIM
  void countPicture();
  countPicture();
  soundPicture();
#endif
#ifdef CHSIM
  for (dbg::poll(); !chgame.nextFrame(); dbg::poll()) dbg::waitInput();   // the wait: only the simulator's script
#else
  static uint32_t next;
  while (int(now() - next) < 0) {}
  next += 1000 / PicturesPerSecond;
  if (int(now() - next) > 60) next = now() + 1000 / PicturesPerSecond;   // far behind (the save): no sprint
#endif
  gfx_wait();
  scratchBlock = NoBlock;
  pictureReads = 0;
  gfx_flushAsync();
  buttonsBefore = buttonsNow;
#ifdef CHSIM
  chgame.pollButtons();
  buttonsNow = chgame.buttons();
#else
  buttonsNow = readButtons();
  static uint8_t held;
  held = buttonsNow & START_BUTTON ? held + 1 : 0;
  if (held == 180) NVIC_SystemReset();   // START held: back to the menu of the card
#endif
}
