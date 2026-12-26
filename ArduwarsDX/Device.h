#pragma once
// The CHGame under the game: the SD card and its cache, drawing into the 16 color screen, buttons, sound, save.
//
// COLOR TEST: the screen buffer holds 4 bits a pixel and all 4 show: 16 colors. There is no clean copy of the map in it.
// What a thing uncovers comes from the card again, laid out so that it takes few blocks (fillMap in MapView.h).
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
#define gfx_scroll awScroll
#include "Chip.h"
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

constexpr uint8_t SlotSize = 224;
constexpr uint8_t MaxSlots = 17;
constexpr uint16_t PoolSize = 4440;     // the map in play in front (at most 1206 bytes), cache slots in the rest
alignas(4) AW_LAST uint8_t pool[PoolSize];
uint16_t slotTag[MaxSlots], slotUsed[MaxSlots], slotClock;
uint8_t crowded;   // 2: the part's first picture is still to come, the slot used last holds what the part before drew last, so that one takes the oldest slot. 1: a part of the view is drawn that may need more pictures than there are slots: a new one takes the slot used last (it is drawn already), not the one used the longest time ago (the next one needed)
uint8_t *slots = pool;
uint8_t slotCount;
#ifndef CHSIM   // the simulator does not read tools/game.py, and has RAM enough
static_assert(GFX_CHUNK_ROWS == 1, "build with tools/game.py: the RAM is counted for it");
#endif
constexpr uint16_t NoTag = 0xFFFF, DataTag = 0x8000;   // DataTag + n: 128 bytes of the data part. Else a piece number.
constexpr uint8_t WindowSize = 128;

#include "CardFile.h"
uint8_t cardRunCount;
constexpr uint32_t NoBlock = 0xFFFFFFFF;
// The start of a map's record, as tools/dxcard.py packs it: size in tiles, the building count, the width of the map picture on the card in 256 pixels, the card
// blocks of the picture as V, H, S, U, C, the blocks between piece MapPieces and the map's first one, the address of the AI's route maps, the bytes that stay in RAM.
struct AWMapHeader { uint8_t w, h, count, wide; uint32_t pics[5], pieces, routes; uint16_t bytes; } mapHdr;
#define mapPics mapHdr.pics
#define mapPieces mapHdr.pieces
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
// must not cost the work of a read's start (its saved registers), so the read is a function of its own. blockNow: the same inside
// its caller, for the rows of a whole screen (rowsAt), which ask the most.
static inline __attribute__((always_inline)) const uint8_t *blockNow(uint32_t n) { return n == scratchBlock ? (uint8_t *)gfx_chunkScratch() : readBlock(n); }
static __attribute__((noinline)) const uint8_t *cardBlock(uint32_t n) { return blockNow(n); }

#include "Tables.h"

// Slots from byte `from` of the pool on, all empty.
static void clearCache(int from) {
  from = (from + 3) & ~3;
  slots = pool + from;
  slotCount = min((PoolSize - from) / SlotSize, MaxSlots);
  memset(slotTag, 0xFF, sizeof(slotTag));
}
static int findSlot(int tag) {
  for (int i = 0; i < slotCount; i++) if (slotTag[i] == tag) return i;
  return -1;
}
// A piece or a data window, from its slot or the card. Stays valid until the next call.
static __attribute__((noinline)) const uint8_t *cached(int tag) {
  static uint8_t last;   // texts ask for the same slot again and again
  int s = slotTag[last] == tag ? last : findSlot(tag);
  if (s < 0) {   // the slot used the longest time ago
    s = 0;
    for (int i = 0; i < slotCount; i++) {
      if (slotTag[i] == NoTag) { s = i; break; }
      if (crowded == 1 ? uint16_t(slotClock - slotUsed[i]) < uint16_t(slotClock - slotUsed[s]) : uint16_t(slotClock - slotUsed[i]) > uint16_t(slotClock - slotUsed[s])) s = i;
    }
    const uint8_t *from = tag & DataTag ? cardBlock((tag & 0x7FFF) >> 2) + (tag & 3) * WindowSize
                                        : cardBlock(PieceBlock + (tag < MapPieces ? 0 : mapPieces) + (tag >> 1)) + (tag & 1) * 256;
    memcpy(slots + s * SlotSize, from, tag & DataTag ? WindowSize : SlotSize);
    slotTag[s] = tag;
  }
  slotUsed[s] = ++slotClock;
  last = s;
  if (crowded) crowded = 1;
  return slots + s * SlotSize;
}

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
AWRect over;             // what was drawn since the map was drawn (boxes, wipes, menus): drawMap repairs it

static void grow(AWRect &a, int x0, int y0, int x1, int y1) {
  if (a.x0 >= a.x1) { a = { x0, y0, x1, y1, x0 }; return; }
  if (x0 < a.x0) a.x0 = x0;
  if (y0 < a.y0) a.y0 = y0;
  if (x1 > a.x1) a.x1 = x1;
  if (y1 > a.y1) a.y1 = y1;
  a.x = a.x0;
}
static __attribute__((noinline)) void growRect(AWRect &a, const AWRect &r, int dx, int dy) { if (r.x0 < r.x1) grow(a, r.x0 + dx, r.y0 + dy, r.x1 + dx, r.y1 + dy); }   // r moved by dx, dy joins a
// The dry run of the map's redraw (ready in MapView.h): `loading` only brings the pieces into RAM, `missing` says that one could not be read now.
// It loads as it always did, a little more than the redraw draws: it looks past the screen's edge too.
bool loading, missing;
static __attribute__((noinline)) void setClip(int x0, int y0, int x1, int y1) {
  if (!loading) {
    x0 = max(x0, 0);
    y0 = max(y0, 0);
    x1 = min(x1, WIDTH);
    y1 = min(y1, HEIGHT);
  }
  clipX0 = x0;
  clipY0 = y0;
  clipX1 = x1;
  clipY1 = y1;
}
// Any of the rectangle is inside the clip rectangle.
static __attribute__((noinline)) bool inClip(int x0, int y0, int x1, int y1) { return x0 < clipX1 && x1 > clipX0 && y0 < clipY1 && y1 > clipY0; }
static __attribute__((noinline)) bool meets(const AWRect &r, int x0, int y0, int x1, int y1) { return x0 < r.x1 && x1 > r.x0 && y0 < r.y1 && y1 > r.y0; }
static void noClip() { setClip(0, 0, WIDTH, HEIGHT); }

// Row y from x0 up to x1: every pixel becomes (pixel & keep) | set. keep and set hold
// 8 pixels, the first of an 8 pixel word in the low 4 bits. From SRAM: the fog and the boxes are made of it. Darkened grass is the dark pine.
RAMFUNC(awSpan) static void rowSpan(int y, int x0, int x1, uint32_t keep, uint32_t set) {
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
// How a piece is drawn, bits: mirrored in a box 24 wide, the dark colors of a unit that is done, black and white swapped, all white.
enum : uint8_t { DrawMirror = 1, DrawDone = 2, DrawSwap = 4, DrawFlash = 8, DrawWhole = 16 };   // DrawWhole: drawPicture does not look at the picture's box
// Rows of a piece (tools/dxcard.py) at screen x, y, a cell of 8 pixels at a time: a word of the screen buffer holds 8.
// The clip rectangle comes as numbers: from SRAM they are cheaper.
RAMFUNC(awPiece) static void pieceRows(const uint8_t *p, int x, int y, int how, int cx0, int cy0, int cx1, int cy1) {
  int wide = p[0], rows = p[1], ox = int8_t(p[2]), left = how & DrawMirror ? x + 16 - ox : x + ox, step = how & DrawMirror ? -8 : 8;
  uint32_t colors = *(const uint32_t *)(p + 4);
  if (how & DrawDone) colors &= 0x77777777u;
  if (how & DrawSwap) colors ^= 0x99999999u;
  if (how & DrawFlash) colors = 0x99999999u;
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
// The card reads of a picture have a limit while the camera moves, so it never comes late: at the new edge a unit that
// needs one more read shows a picture later. The cursor's place is drawn once its units are in RAM (ready).
constexpr uint8_t ReadLimit = 3, ReadyLimit = 6;
static bool noRead(int piece, int limit);
// Draws a piece. Returns how many pieces of its picture follow it.
static __attribute__((noinline)) int drawPiece(int piece, int x, int y, int how) {
  if (loading && (missing || noRead(piece, ReadyLimit))) { missing = true; return 0; }
  const uint8_t *p = cached(piece);
  if (!loading) {
    COUNT(pieces, 1);
    COUNT(pixels, p[0] * 8 * p[1]);
    pieceRows(p, x, y, how, clipX0, clipY0, clipX1, clipY1);
  }
  return p[4] & 15;
}
// Picture n of the units (tools/dxcard.py): 1 or 2 pieces in one block, the first one's unused nibble says if one follows.
static __attribute__((noinline)) void drawUnitPic(int n, int x, int y, int how) {
  n *= 2;
  if (drawPiece(n, x, y, how)) drawPiece(n + 1, x, y, how);
}
static __attribute__((noinline)) void drawPicture(int picture, int x, int y, int how = 0) {
  const AWPicture &p = pictures[picture];
  if (!(how & DrawWhole) && !inClip(x + p.x0, y + p.y0, x + p.x1, y + p.y1)) return;   // not worth a read
  for (int i = 0; i < p.count; i++) drawPiece(p.first + i, x, y, how);
}

enum : uint8_t { Black = 0, Dark = 8, Light = 1, White = 9 };   // palette numbers (standin_colors.py)
static __attribute__((noinline)) void fillRect(int x, int y, int w, int h, uint8_t gray) {
  grow(over, x, y, x + w, y + h);
  for (int r = y; r < y + h; r++) span(r, x, x + w, 0, gray * 0x11111111u);
}

// ---- Buttons and pictures ----

uint8_t buttonsNow, buttonsBefore;
static __attribute__((noinline)) bool justPressed(int b) { return buttonsNow & ~buttonsBefore & b; }

#ifdef CHSIM
static void soundPicture();   // Music.h
#endif
#ifdef CHSIM   // the library's driver knows no top bar and no wipe: they go into the buffer until the picture is sent
static void barIn(bool on) {
  static uint8_t under[HEIGHT * GFX_FB_STRIDE];
  static bool in;
  if (!on && in) memcpy(gfx_fb, under, sizeof under);
  in = on && (barOn || shut || lineSide);
  if (!in) return;
  memcpy(under, gfx_fb, sizeof under);
  for (int y = 0; y < HEIGHT; y++) if (y < shut || y >= HEIGHT - shut) memset(gfx_fb + y * GFX_FB_STRIDE, 0, GFX_FB_STRIDE);
  if (barOn) for (int y = 0; y < BarH; y++) barLine(y, (uint32_t *)(under + y * GFX_FB_STRIDE), (uint32_t *)(gfx_fb + y * GFX_FB_STRIDE));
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
