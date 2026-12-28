#pragma once
// The match map on the screen. Every picture is made fresh, row by row, in one run from the card: while a block comes in, the rows of the one before are made.
// Nothing scrolls and nothing is patched, so every picture takes the same time.
// The card holds the map as slabs, one every 48 pixels, each 176 pixels wide (slabs in tools/dxcard.py). A row is 34 words: 22 of colors,
// then 6 bytes for each column of 24 pixels that say for each pixel how many diagonals in front of the ground there the thing stands that it shows (0: the ground itself).
// The rows lie packed on the card (packRow there, RowUnpack.h here), a list says where every 16th begins.
// With them a tree, a mountain or a building is dark in the fog as a whole and hides what stands behind it.
constexpr int TopRows = 44;                         // black rows over the map (SlabTop in tools/dxcard.py), 2 black columns left of it
constexpr uint8_t MaxThings = 120, MaxLive = 28;    // ponytail: more things than that in one view or on one row are left out. 46 units side by side, all hurt and dug in: 76 and 20
constexpr int Cover = 35, LineRoom = Cover + 24;   // a row's buffer: a word that is free, the row, a free one, what clouds cover in each of its 22 words and one more
enum : uint8_t { HowMirror = 1, HowDone = 2, HowSwap = 4, HowFlash = 8, HowClear = 16 };   // the dark colors of a unit that is done, black and white swapped, all white, the clouds leave it free
// A picture over the map. p: its next row, in its slot. x: its left edge in the slab, in pixels, then in bytes. y: its first row on the map picture.
// sum: the diagonal it stands on, from the view's first one on: what stands more in front hides it.
// The last four are no part of it, but lists as long: order: the things from the back to the front, byRow: by their first row, rank: a thing's place in order.
struct AWThing { uint16_t p; int16_t x, y; uint16_t tag; uint8_t rows, slot, how; int8_t sum; uint8_t key, order, byRow, rank; };
static_assert(sizeof(AWThing) == 16, "poolTop in Device.h");
static inline __attribute__((always_inline)) AWThing &thing(int i) { return ((AWThing *)(pool + PoolSize))[~i]; }   // the first one at the pool's end
static uint8_t live[MaxLive], thingCount;
static int slabX;                                   // the slab's first column on the map picture
static struct { uint32_t from; uint16_t at[10], first; } rowPlaces;   // where the rows of the view lie on the card, in bytes: each 16th row, from group `first` on, counted from `from` on
static const uint8_t *rowAt;                        // the next packed row in the scratch buffer, 0: no block of the map comes in
static bool cardLost;                               // the card stopped in the middle of a picture
static struct {
  uint32_t edge[2], tall;           // this row: the pixels of the next diagonal's tile, for even and odd columns. The columns with something that stands up, 8 bits higher those a unit shows through. 0: not even clouds
  uint32_t march;                   // the outline of the range: 4 pixels of each color
  uint32_t m0, m1;                  // the top bar stays in the picture: what the map leaves alone in its first and its last word of a row
  uint8_t drift;                    // how many pixels the odd rows' clouds stand to the right, 0 to 14. The even rows' go the other way: 14 less that
  uint8_t i0, i1, shift, right, odd, runs, mixed, lines;   // those words. right: the border of the two tiles in column 0 runs down to the right
  bool bar, dim;                    // dim: the dark map under a card
  uint8_t run[8], col[8], fog[8], at[8], kind[8];   // this band: words that lie in the fog from, to. The columns with some fog, and which diagonals. The columns with the range's lines
  struct Place { uint8_t x, y; } *clearEnd, clearing[MaxUnits];   // the clouds leave the units of the side that is shown free: where their pictures begin, x in the slab + 40, y on the map picture, its low 8 bits
} view;
// Of each column of the slab: a bit for each diagonal, from the view's first one on. fogAround begins 2 columns to the left and 2 diagonals above: a tile's fade looks at the tiles around it.
static uint32_t rangeOf[8], fogAround[12];
static int16_t firstCol, firstSum;                  // which column and diagonal of the map these begin with
#include "FogEdge.h"
// This band's fades: how many edges each column with some fog has, then which ones, one column after the other: where in fogEdge, in steps of 48, * 2 + 1 for the right half of the tile.
// They lie on the stack while the rows are drawn (drawRows).
constexpr int MaxFades = 8 + 56;
static uint8_t *fades;

#pragma GCC push_options
#pragma GCC optimize ("Os", "move-loop-invariants", "tree-loop-im", "tree-loop-optimize", "caller-saves")
ROOM(map, wide) static uint32_t wide(uint32_t m) {   // 8 bits, each becomes 4
  m = (m | m << 12) & 0x000F000F;
  m = (m | m << 6) & 0x03030303;
  m = (m | m << 3) & 0x11111111;
  return (m << 4) - m;
}
static inline __attribute__((always_inline)) uint32_t dark(uint32_t v) { return (v & 0x77777777) | (v >> 3 & v >> 1 & ~(v | v >> 2) & 0x11111111); }   // the colors of the fog. Number 10 turns into 3
// The range in a row. It lies in the program, not in the room: that is full, and only a map with a range needs it.
static __attribute__((noinline)) void rangeRow(uint32_t *line, int dy) {
  const uint32_t dots = 0x000F000F << (dy & 1) * 8, ink = (view.march | view.march >> 16 | view.march << 16) & dots;   // of the strike zone
  for (int i = 0; i < view.lines; i++) {   // the outline is 4 pixels wide in a row, the dots between two tiles 1
    const int r = view.kind[i];
    int u = view.at[i] + (r & 4 ? 2 * dy - 2 : 22 - 2 * dy);
    uint32_t set = view.march, n = 0xFFFF;
    if (r >> 4) {   // dots on the part of the 24 pixels that lies in it
      uint32_t *o = line + (view.at[i] >> 3), *const end = view.at[i] < 168 ? o + 3 : o + 1;   // the last column has 8 pixels
      if (r & 8) { do *o = (*o & ~dots) | ink; while (++o < end); continue; }
      for (int left = u + 2 - view.at[i]; o < end; o++, left -= 8) {
        uint32_t m = left <= 0 ? 0 : left > 7 ? ~0u : (1u << 4 * left) - 1;   // left of the line
        if (r & 32) m = ~m;
        *o ^= (*o ^ ink) & dots & m;
      }
    }
    if (r & 8) { u += r & 4 ? 1 : 2; set = 0xEEEEEEEE; n = 15; }
    if (u < 0) continue;
    uint32_t *at = line + (u >> 3);
    const int s = (u & 7) * 4;
    *at ^= (*at ^ set) & n << s;
    if (s > 16 && at < line + 21) at[1] ^= (at[1] ^ set) & n >> (32 - s);
  }
}
// The ground of a row in the slab: the fog, a black checker over dark colors, where clouds are dark clouds in place of the black, and the lines of the range.
static inline __attribute__((always_inline)) void rowGround(uint32_t *line, int dy, uint32_t checker) {
  const uint32_t low = (1u << 2 * dy) - 1, high = 0xFFFFFF & ~(0xFFFFFFu >> 2 * dy);
  view.edge[0] = view.right ? low : high;
  view.edge[1] = view.right ? high : low;
  const uint32_t tall = view.tall = line[33] >> 16 | line[33] << 16;
  for (const uint8_t *r = view.run, *end = r + view.runs * 2; r != end; r += 2)
    for (uint32_t *o = line + r[0], *last = line + r[1]; o != last; o++) *o = dark(*o) & (checker | o[Cover]);
  const uint8_t *fade = fades + 8;
  for (int i = 0; i < view.mixed; i++) {
    const int col = view.col[i];
    uint32_t f = view.fog[i], m = view.edge[col & 1];
    uint32_t soft = 0, dots = 0;   // the fade of the seen tiles beside the fog: the dark pixels, the black ones
    for (int n = fades[i]; n; n--) { const int e = *fade++; const uint32_t *p = fogEdge[0][0][e & 1] + (e >> 1) * 48 + dy * 4; soft |= p[0]; dots |= p[1]; }
    if (tall >> col & 1) {   // the fog of the tile that the pixel belongs to
      const uint16_t *k = (const uint16_t *)(line + 22) + col * 3;
      const uint32_t e = m, h1 = k[1], b0 = k[0] | (h1 & 255) << 16, b1 = h1 >> 8 | k[2] << 8;
      soft &= ~(b0 | b1);   // what stands up is light as a whole
      dots &= ~(b0 | b1);
      m = 0;
      for (int j = 0; j < 2; j++, f >>= 1) {
        const uint32_t a = ((-(f & 1) & ~b0) | (-(f >> 1 & 1) & b0)) & ~b1 | ((-(f >> 2 & 1) & ~b0) | (-(f >> 3 & 1) & b0)) & b1;
        m |= j ? a & e : a & ~e;
      }
    } else {
      f &= 3;
      if (!f) m = 0; else if (f == 3) m = ~0u; else if (f == 1) m = ~m;
    }
    dots |= m;
    m = (m | soft) & (col == 7 ? 255 : 0xFFFFFF);   // the last column has 8 pixels
    for (uint32_t *o = line + col * 3; m; o++, m >>= 8, dots >>= 8) if (const uint32_t here = m & 255) {
      const uint32_t all = wide(here), black = (dots & 255) == here ? all : wide(dots & 255);
      *o ^= (*o ^ (dark(*o) & (checker | o[Cover] | ~black))) & all;
    }
  }
  if (view.lines) rangeRow(line, dy);
}
// The things of a row into a row of `size` bytes. Their bytes (packed in tools/dxcard.py) are read as a stream of words, moved to where the row's words begin.
ROOM(map, rowThings) static void rowThings(uint32_t *line, int size, int y, int band, int count) {
  for (const uint8_t *l = live, *lEnd = live + count; l != lEnd; l++) {
    AWThing &t = thing(*l);
    if (unsigned(y - t.y) >= t.rows) continue;
    const uint8_t *p = pool + t.p;
    const int head = *p++, how = t.how;
    int n = head & 15, a = head >> 4;
    t.p += 1 + n;
    if (!n) continue;
    const int mirror = how & HowMirror;
    if (mirror) { a = 16 - a - n; p += n - 1; }
    a += t.x;   // its first byte in the row
    if (a < 0) { n += a; if (mirror) p += a; else p -= a; a = 0; }
    if (n > size - a) n = size - a;
    if (n <= 0) continue;
    const int in = a & 3, words = (in + n + 3) >> 2, at = a >> 2;
    uint32_t allow[5];
    for (int i = 0; i < words; i++) allow[i] = ~0u;
    if (view.tall) {   // something stands up in this row
      const int front = t.sum - band;
      if (front < 4) for (int i = 0; i < words; i++) {
        allow[i] = ~line[Cover + at + i];
        const int col = (at + i) * 11 >> 5;
        if (!(view.tall >> col & 1)) continue;
        const int w = at + i - col * 3;
        const uint8_t *z = (const uint8_t *)(line + 22) + col * 6 + w;
        const uint32_t b0 = z[0], b1 = z[3], any = b0 | b1, e = view.edge[col & 1] >> w * 8;
        if (!any) continue;
        uint32_t here = any, next = any;   // from 1 on, from 2 on, 3
        if (front >= 1) here = front == 1 ? b1 : front == 2 ? b0 & b1 : 0;
        if (front >= 2) next = front == 2 ? b1 : b0 & b1;
        uint32_t hide = wide(((here & ~e) | (next & e)) & 255);
        if (view.tall >> col >> 8 & 1) hide &= y & 1 ? 0x0F0F0F0F : 0xF0F0F0F0;   // an HQ's top: every other pixel
        allow[i] &= ~hide;
      }
    }
    allow[0] &= ~0u << in * 8;
    allow[words - 1] &= ~0u >> (-(in + n) & 3) * 8;
    const uint32_t keep = how & HowDone ? 0x77777777 : how & HowFlash ? 0 : ~0u, turn = how & HowFlash ? 0x99999999 : how & HowSwap ? 0xAAAAAAAA : 0x33333333;
    uint32_t *w = line + at;
    const uint32_t *h = allow, *hEnd = allow + words;
    const uintptr_t z = uintptr_t(p) + (mirror ? in : -in);   // the byte that goes to the first word's first place
    const uint32_t *q = (const uint32_t *)(z & ~uintptr_t(3));
    const int s = (mirror ? 3 - (z & 3) : z & 3) * 8, back = 31 - s;
    uint32_t now = *q;
    do {
      const uint32_t next = mirror ? *--q : *++q;
      uint32_t v;
      if (mirror) {   // the pixels the other way round
        v = now << s | next >> 1 >> back;
        v = v >> 16 | v << 16;
        v = (v >> 8 & 0x00FF00FF) | (v & 0x00FF00FF) << 8;
        v = (v >> 4 & 0x0F0F0F0F) | (v & 0x0F0F0F0F) << 4;
      } else v = now >> s | next << 1 << back;
      now = next;
      uint32_t m = v | v >> 1;
      m |= m >> 2;
      m &= 0x11111111;
      m = (m << 4) - m;
      *w ^= (*w ^ (v & keep) ^ turn) & m & *h++;
      w++;
    } while (h != hEnd);
  }
}
// The next block of the run begins to come into the scratch buffer, the one before is used up. The file goes on elsewhere on the card, or the card takes its time: blockComes.
static __attribute__((noinline)) void moreRows() {
  uint8_t *b = (uint8_t *)rowsOut;
  rowAt = b + 1;
  if (cardLost) return;   // the picture is made anew
  while (card::missing()) {}   // what fills the block up
  if (runNext == runLast) card::blockEnd();
  if (runNext != runLast && card::blockNext(b)) runNext++;
  else cardLost = !blockComes(runNext, cardRunCount, b);
}
// A row lies on the card in up to 2 parts, none goes on in the next block. A block's first byte says how many at its end are not used.
ROOM(map, partComes) static const uint8_t *partComes() {   // waits until all of the next part is there (MaxPart in tools/dxcard.py at most)
  const uint8_t *at = rowAt;
  const int more = (uint8_t *)rowsOut + 512 - 162 - at;
  while (int(card::missing()) > more && card::missing()) {}
  return at;
}
ROOM(map, partOver) static void partOver(const uint8_t *at) { rowAt = at; if (at + *(uint8_t *)rowsOut >= (uint8_t *)rowsOut + 512) moreRows(); }
// The clouds over a row. Two layers slide against each other, one has the even rows, the other the odd ones: thin where only one is. part: a word with 2 bits for each 16 pixels and in
// its low 8 bits how many words the part has, then for each a word, or half a one, or nothing (packRow in tools/dxcard.py, layers in tools/mapfog.py): a color for every second pixel,
// those of the first 8 in the even places, those of the next 8 in the odd ones. 0: no cloud. What they cover is noted behind the row. y: the row on the map picture.
// Around the units of the side that is shown the clouds have a clearing, 44 x 38 pixels, and a rim of 60 x 52 with half of the dots.
#ifndef CHSIM
// The program for it lies on the card as a block of a picture (tools/rowclouds.S), drawMap has it brought to where these are unpacked (pictureBlock in Device.h).
static_assert(offsetof(decltype(view), shift) - offsetof(decltype(view), drift) == 3 && offsetof(decltype(view), clearEnd) - offsetof(decltype(view), drift) == 52
              && offsetof(decltype(view), clearing) - offsetof(decltype(view), drift) == 56, "tools/rowclouds.S");
#define rowClouds ((void (*)(uint32_t *, const uint32_t *, int, const uint8_t *))_end)
#else
static void rowClouds(uint32_t *line, const uint32_t *part, int y, const uint8_t *) {
  static const uint8_t half[26] = { 30, 30, 30, 30, 30, 29, 29, 29, 29, 28, 28, 27, 27, 26, 25, 25, 24, 23, 22, 20, 19, 18, 16, 14, 12, 8 };
  memset(line + Cover, 0, 22 * 4);
  for (auto *c = view.clearing; c != view.clearEnd; c++) if (const int d = abs(int8_t(y - c->y - 13)), mid = c->x - 28; d < 26)
    for (int k = 0; k < 2; k++) for (int w = k ? half[d] * 2 - 38 : half[d], x = max(0, mid - w); x < min(176, mid + w); x++)   // the rim, then without it
      if (k || (x ^ y) & 4) line[Cover + x / 8] |= 15u << (x & 7) * 4;
  const int odd = y & 1, drift = odd ? view.drift : 14 - view.drift, a = ((drift & 7) + odd) * 4, back = 31 - a;
  const uint32_t *first = line + (view.shift >> 3) - 1;
  uint32_t bits = *part, before = 0, *o = line - 2 + (drift >> 3);
  const uint16_t *h = (const uint16_t *)(part + 1);
  for (int i = 0; i < 12; i++, bits <<= 2) {
    uint32_t w = 0;
    if (bits >> 31) {
      w = *h++;
      if (bits >> 30 & 1) { w = (w | w << 14) & 0x33333333; w = (w << 2) + (w & 0x11111111) + 0x11111111; }   // 0 to 3: colors 1, 6, 9, 14
      else w |= *h++ << 16;
    }
    for (int j = 0; j < 2; j++, o++, w >>= 4) {
      const uint32_t p = w & 0x0F0F0F0F, v = p << a | before >> 1 >> back;
      before = p;
      if (o < first || o > first + 17) continue;
      const uint32_t m = ((v | v >> 1) & 0x11111111) * 15 & ~o[Cover];
      *o = (*o & ~m) | (v & m);
      o[Cover] = m;
    }
  }
}
#endif
#include "RowUnpack.h"
// The next row of the slab, unpacked.
constexpr int Past = -999;
ROOM(map, unpackRow) static void unpackRow(uint32_t *to, int y) {   // y: the row on the map picture, Past: only go past it
  partOver(rowUnpack(partComes(), to));
  if (!(to[33] & 1)) return;   // no clouds
  const uint32_t *at = (const uint32_t *)(uintptr_t(partComes() + 3) & ~uintptr_t(3));   // they begin at a whole word
  if (y != Past) rowClouds(to, at, y, &view.drift);
  partOver((const uint8_t *)(at + (*at & 255)));
}
static __attribute__((noinline)) void skipRow() { uint32_t none[34]; unpackRow(none, Past); }   // its room is not on the stack while the others are drawn
static __attribute__((noinline)) void barEdge(int y) {   // between the strips in row y of the screen
  int l, r;
  if (y < BarDay) { l = bar.day - (y >> 1); r = bar.cash - (y >> 1); }
  else { const int j = (y - BarDay) >> 1; l = bar.units ? bar.units - j : 0; r = bar.charge > FullCharge ? 128 : 86 - j; }
  view.i0 = l >> 3; view.i1 = (r + 7) >> 3;
  view.m0 = (1u << (l & 7) * 4) - 1; view.m1 = r & 7 ? ~0u << (r & 7) * 4 : 0;
}
// The next n rows of the slab, to `to` in the screen buffer. y: the first one on the map picture, dy rows below the band's start.
ROOM(map, blockRows) static void blockRows(int n, uint32_t *to, int y, int band, int dy, int count) {
  uint32_t room[1 + LineRoom], *const line = room + 1;
  bool covered = true;   // something is noted behind the row
  for (; n; n--, y++, dy++, to += 16) {
    unpackRow(line, y);
    const bool clouds = line[33] & 1;
    if (!clouds && covered) for (uint32_t *o = line + Cover, *end = o + 22; o != end; o++) *o = 0;
    covered = clouds;
    rowGround(line, dy, y & 1 ? 0x0F0F0F0F : 0xF0F0F0F0);
    if (count) rowThings(line, 88, y, band, count);
    int i0 = 0, i1 = 16;
    if (view.bar && to < (uint32_t *)gfx_fb + BarH * 16) { barEdge((to - (uint32_t *)gfx_fb) >> 4); i0 = view.i0; i1 = view.i1; }   // the top bar's pixels stay
    const uint32_t k0 = to[i0], k1 = to[i1 - 1], *from = line + (view.shift >> 3) + i0;
    const int s = (view.shift & 7) * 4, back = 31 - s;
    const bool dim = view.dim;
    uint32_t now = *from;
    for (uint32_t *w = to + i0, *end = to + i1; w != end; w++) {
      const uint32_t a = *++from;
      uint32_t v = now >> s | a << 1 << back;
      if (dim) v = dark(v);
      *w = v;
      now = a;
    }
    if (i0 || i1 < 16) { to[i0] ^= (to[i0] ^ k0) & view.m0; to[i1 - 1] ^= (to[i1 - 1] ^ k1) & view.m1; }
  }
}
#pragma GCC pop_options

// Something joins the picture. key: what comes later covers it. part: which one of the arrow's pieces.
static __attribute__((noinline)) void addThing(int key, int tag, int x, int y, int sum, int how = 0, int part = 0) {
  x -= slabX;
  if (how & HowClear) { auto *c = view.clearEnd; view.clearEnd = c + 1; c->x = x + 40; c->y = y; }
  if (x + (tag >= LookTag ? 28 : 48) <= view.shift || x - 4 >= view.shift + WIDTH || y <= camY - 26 || y >= camY + HEIGHT || thingCount == MaxThings) return;
  int i = thingCount;
  poolTop = PoolSize - (i + 1) * sizeof(AWThing);
  if (poolEnd > poolTop) makeRoom(0, slotClock + 1);
  thing(i) = { uint16_t(part), int16_t(x), int16_t(y), uint16_t(tag), 0, uint8_t(findSlot(tag)), uint8_t(how), int8_t(sum), uint8_t(key) };
  for (; i > 0 && thing(thing(i - 1).order).key > key; i--) thing(i).order = thing(i - 1).order;
  thing(i).order = thingCount++;
}
static __attribute__((noinline)) void addSmall(int key, int n, int x, int y, int sum, int how = 0) { addThing(key, SmallTag + n, x, y, sum, how); }

// A thing's picture begins: its first row and where it stands. The rows above row `top` of the map picture are over.
static __attribute__((noinline)) void beginThing(AWThing &t, int top) {
  const uint8_t *p = slotData(t.slot), *q = p;
  if (t.tag == ArrowTag) q += ((const uint16_t *)p)[t.p];
  t.rows = q[0];
  t.y += int8_t(q[1]);
  t.x = (t.x + int8_t(q[2])) >> 1;
  for (q += 3; t.rows && t.y < top; t.y++, t.rows--) q += 1 + (*q & 15);
  t.p = q - p;
  if (!t.rows) { t.rows = 1; t.y = -999; }   // all of it is over
}
// What the things from row y on need comes into RAM, as far as there is room. Returns the row to draw to.
// slotUsed is the time less the rows until a picture is needed again, in this picture or the next one: the one needed last makes room.
static int bringThings(int y, int end) {
  const uint16_t now = slotClock += 512;
  for (int i = 0; i < thingCount; i++) {
    const AWThing &t = thing(i);
    if (t.slot == NoSlot || slotTag[t.slot] != t.tag) continue;
    const int rows = t.y > y ? t.y - y : t.rows && t.y + t.rows <= y ? max(t.y - y + HEIGHT, 1) : 0;
    if (uint16_t(now - slotUsed[t.slot]) > rows) slotUsed[t.slot] = now - rows;
  }
  bool full = false;
  for (int i = 0; i < thingCount; i++) {
    AWThing &t = thing(thing(i).order);
    if (t.y >= end || (t.rows && t.y + t.rows <= y)) continue;   // not now
    if (t.slot == NoSlot || slotTag[t.slot] != t.tag) t.slot = findSlot(t.tag);
    if (t.slot == NoSlot) t.slot = bring(t.tag, now);
    if (t.slot == NoSlot) {
      if (t.y > y) end = t.y;
      else full = true;   // too many different ones side by side: it begins as soon as another one is over
      continue;
    }
    slotUsed[t.slot] = now;
    if (!t.rows) beginThing(t, y);
  }
  if (full) for (int i = 0; i < thingCount; i++) { const AWThing &t = thing(i); if (t.rows && t.y + t.rows > y) end = min(end, t.y + t.rows); }
  return end;
}
static void slotPlaces(int sign) { for (int i = 0; i < thingCount; i++) { AWThing &t = thing(i); if (t.slot != NoSlot && t.rows) t.p += sign * slotAt[t.slot]; } }   // p: from the pool's start on, or from the slot's

// The edges of tile j of column i in this band that fade: j 0 is the one the band ends in, 1 the one it begins in. Its neighbours lie in the same column and the ones beside it:
// the one above shares a side, the one two above only a corner. Sides and corners count around the tile from its upper left on. Returns the end of the list.
static __attribute__((noinline)) uint8_t *fadesOf(uint8_t *to, int i, int j, int band) {
  const int n = band + j, left = (view.right ^ (i & 1)) != j;   // the column is the tile's left half
  const uint32_t *const o = fogAround + 2 + i;   // from here on bit n + 2 is the tile
  if (o[0] >> (n + 2) & 1) return to;   // all of it is fog
  const uint32_t here = o[0] >> n, there = o[left ? 1 : -1] >> n, a = left ? here : there, b = left ? there : here;   // its left half's column, its right half's
  const uint32_t side = (a >> 1 & 1) | (b & 2) | (b >> 1 & 4) | (a & 8);
  const uint32_t corner = (here & 1) | (o[left ? 2 : 1] >> (n + 2) & 1) << 1 | (here >> 2 & 4) | (o[left ? -1 : -2] >> (n + 2) & 1) << 3;
  if (!(side | corner)) return to;
  const int from = !left + (j ? 0 : 2);   // the band's rows are the tile's lower half
  auto add = [&](int k) { *to++ = k * 4 + from; };
  const int s = firstSum + n, d = firstCol + i - !left, c = (s + d) >> 1, y = (s - d) >> 1;
  const int ground = unsigned(c) < mapW && unsigned(y) < mapH ? gridAt(c, y) & 23 : 0;
  if (ground > 15 || ground == 1 || ground == 2) {   // a building, a forest, a mountain: only a little, at the two front sides
    if ((side & 12) == 12) add(14);
    else if (side & 12) add(side & 4 ? 12 : 13);
    else if (corner & 4) add(15);
  } else for (int k = 0; k < 4; k++) {   // side k, the next one and the corner between them
    const int me = side >> k & 1, next = side >> (k + 1 & 3) & 1;
    if (me && next) add(4 + k);
    else if (me) { if (!(side >> (k + 3 & 3) & 1)) add(k); }
    else if (!next && corner >> k & 1) add(8 + k);
  }
  return to;
}
// What the rows between two diagonals have in common.
static __attribute__((noinline)) void bandOf(int band) {
  view.right = ~(band + view.odd) & 1;
  int runs = 0, mixed = 0, lines = 0;
  uint8_t *to = fades + 8;
  for (int i = view.shift / 24; i <= (view.shift + WIDTH - 1) / 24; i++) {
    const int f = fogAround[i + 2] >> (band + 2) & 31, r = rangeOf[i] >> band & 3;
    uint8_t *const had = to;
    const uint32_t *const o = fogAround + i;
    if (f != 31 && (o[0] | o[1] | o[2] | o[3] | o[4]) >> band & 63) to = fadesOf(fadesOf(to, i, 0, band), i, 1, band);
    if (f == 31) {
      const int end = min(i * 3 + 3, 22);
      if (runs && view.run[runs * 2 - 1] == i * 3) view.run[runs * 2 - 1] = end;
      else { view.run[runs * 2] = i * 3; view.run[runs * 2 + 1] = end; runs++; }
    } else if (f || to != had) { fades[mixed] = to - had; view.col[mixed] = i; view.fog[mixed++] = f; }
    if (r) {
      const int down = (i & 1) ^ view.right;
      view.at[lines] = i * 24;
      view.kind[lines++] = down << 2 | (r == 3) << 3 | (zoneOn() ? (down ? r >> 1 | (r & 1) << 1 : r) << 4 : 0);   // 16, 32: left and right of the line lies in the strike zone
    }
  }
  view.runs = runs; view.mixed = mixed; view.lines = lines;
}
// The view begins at row y of the map picture. list: that of the slab and of the step its clouds are in, a window of the data part: where the picture begins, then where each 16 rows lie from there on.
static __attribute__((noinline)) void openRows(int list, int y) {
  static uint32_t shown;
  const uint32_t first = (y + TopRows) >> 4, me = list << 8 | first;
  if (me == shown) return;
  const uint8_t *l = cached(DataTag | list);
  shown = me;
  rowPlaces.first = first;
  memcpy(&rowPlaces.from, l, 4);
  memcpy(rowPlaces.at, l + 4 + first * 2, sizeof rowPlaces.at);
}
static uint32_t rowPlace(int row) { return rowPlaces.from + rowPlaces.at[(row >> 4) - rowPlaces.first]; }   // where the 16 rows with this one begin
// Rows y up to `end` of the map picture. False: the card stopped.
static __attribute__((noinline)) bool drawRows(int y, int end) {
  int row = y + TopRows;
  uint8_t *b = scratch(), edges[MaxFades];
  fades = edges;
  slotPlaces(1);
  for (int i = 0; i < thingCount; i++) {   // nearly in order already
    const uint8_t me = thing(i).order;
    int k = i;
    thing(me).rank = i;
    for (; k > 0 && thing(thing(k - 1).byRow).y > thing(me).y; k--) thing(k).byRow = thing(k - 1).byRow;
    thing(k).byRow = me;
  }
  const int from = y - 28 + 12 * 64;
  int band = from / 12 - (camY - 28 + 12 * 64) / 12, dy = from % 12;
  cardLost = false;
  rowAt = 0;
  bool fresh = true;
  int count = 0, next = 0;   // live: the things that began and are not over, from the back to the front
  while (y < end && !cardLost) {
    if (!rowAt) {   // from the 16 rows that hold this one on they come one behind the other
      const uint32_t to = rowPlace(row);
      cardLost = !blockComes(to >> 9, cardRunCount, b);
      rowAt = b + (to & 511);
      for (int k = row & 15; k; k--) skipRow();
    }
    const int stop = (row | 3) + 1 - TopRows, n = min(min(end, stop) - y, 12 - dy);
    if (fresh) bandOf(band);
    int k = 0;
    for (int i = 0; i < count; i++) { const AWThing &t = thing(live[i]); if (t.y + t.rows > y) live[k++] = live[i]; }
    count = k;
    for (; next < thingCount; next++) {
      const uint8_t me = thing(next).byRow;
      const AWThing &t = thing(me);
      if (t.y >= y + n) break;
      if (t.slot == NoSlot || !t.rows || t.y + t.rows <= y || count == MaxLive) continue;
      int i = count++;
      for (; i > 0 && thing(live[i - 1]).rank > t.rank; i--) live[i] = live[i - 1];
      live[i] = me;
    }
    blockRows(n, (uint32_t *)gfx_fb + (y - camY) * 16, y, band, dy, count);
    y += n; row += n; dy += n;
    fresh = dy == 12;
    if (fresh) { dy = 0; band++; }
  }
  if (rowAt && !cardLost) card::blockEnd();
  slotPlaces(-1);
  return !cardLost;
}

// One picture alone, over what is on the screen already: screen x (even), y, inside the clip's rows.
static __attribute__((noinline)) void drawThing(int tag, int x, int y, int how) {
  InRoom<Room_map> in;
  cached(tag);
  AWThing &t = thing(0);
  const int left = clipX0 >> 3;   // the clip's left edge counts in steps of 8
  t = { 0, int16_t(x - left * 8), int16_t(y), uint16_t(tag), 0, uint8_t(findSlot(tag)), uint8_t(how), 0 };
  thingCount = 0;
  if (y < BarH) barDrawn = false;
  beginThing(t, clipY0);
  t.p += slotAt[t.slot];
  live[0] = view.tall = 0;
  for (; t.rows && t.y < clipY1; t.y++, t.rows--) { const int row = t.y; if (row >= 0) rowThings((uint32_t *)gfx_fb + row * 16 + left, (clipX1 >> 1) - left * 4, row, 0, 1); }
}
static int lookOf(int side, int kind, int facing) { return LookTag | ((side * KindCount + kind) * 2 + (facing >> 1 & 1)) * 8; }   // the unit's 8 steps (LookBlocks)
static int turned(int facing) { return (facing + 1) >> 1 & 1; }   // HowMirror
static int beat() { return pictureCount >> 3 & 7; }   // the step all units want
// A unit's picture, step by step, on a strip, a band or in the shop. x even.
static __attribute__((noinline)) void unitPic(int unit, int step, int x, int y, int how) { drawThing(LookTag | unit * 16 | step, x, y, how); }   // unit: its side * KindCount + its kind

// The fog and the range of the view, a bit a tile.
static __attribute__((noinline)) void viewBits(int col, int s0) {
  memset(fogAround, 0, sizeof fogAround);
  firstCol = col; firstSum = s0;
  memset(rangeOf, 0, sizeof rangeOf);
  for (int k = -2; k < 10; k++) {   // the tiles one below the other: each step is a column and a row more. Each lies in two columns
    const int d = col + k, first = (s0 + d) & 1;
    int c = (s0 - 2 + first + d) >> 1, r = c - d;
    for (int n = first; n < 21; n += 2, c++, r++) {
      if (unsigned(c) >= mapW || unsigned(r) >= mapH) continue;
      const uint32_t bit = 1u << n, low = bit >> 2;
      if (isFog(c, r)) { fogAround[k + 2] |= bit; if (k < 9) fogAround[k + 3] |= bit; }
      if (unsigned(k + 1) > 8) continue;
      if (rangeOn && (zoneOn() ? inZone(c, r) : inRange(c, r))) { if (k >= 0) rangeOf[k] |= low; if (k < 7) rangeOf[k + 1] |= low; }
    }
  }
}
// All that lies on the map in the view. Returns a bit for each slot whose unit steps.
static __attribute__((noinline)) uint32_t listThings(int col, int s0) {
  uint32_t moving = 0;
  thingCount = 0;
  view.clearEnd = view.clearing;
  const int cursorSum = cursorOn && cursorShown ? cursorC + cursorR : -99;
  for (int side = 0; side < 2; side++)
    for (int i = 0; i < match.unitCount[side]; i++) {
      const AWUnit &u = unitOf(side, i);
      const bool walks = walking && side == selSide && i == selUnit;
      const int c = walks ? walkC : u.c, r = walks ? walkR : u.r, sum = c + r - s0, n = &u - match.units[0];
      if (unsigned(sum + 1) > 16 || unsigned(c - r - col + 2) > 10 || inside(side, i) || (side != viewer && isFog(c, r)) || n + 1 == spot) continue;
      const int x = walks ? walkX : unitX(u), y = walks ? walkY : unitY(u), key = (c + r) * 4 + 3, lift = planeLift(u.kind());
      const bool done = u.moved && !walks;
      int tag = lookOf(side, u.kind(), u.facing);
      const int s = findLook(tag);
      if (s == NoSlot) tag |= beat();
      else { tag = slotTag[s]; if (!done && !spot) moving |= 1 << s; }
      addThing(key, tag, x, y - lift, sum, turned(u.facing) | done * HowDone | (n + 1 == flash) * HowFlash | (side == viewer) * HowClear);
      if (lift || (u.fortified && !walks)) addSmall(key, SmallBags + (lift != 0), x, y + 15, sum);   // sandbags, or a plane's shadow
      if (u.health < 10) addSmall(255, SmallHealth + u.health, x + 18, y + 16, 99);   // over everything, so nothing in front can hide it
      if (walks) continue;
      if (capacity(u.kind())) for (int k = 0, at = 0; (k = cargoAt(side, c, r, k)) != 255; k++, at += 8) addSmall(key, SmallMarks + 3, x + at, y + 18, sum);   // a box per unit inside
      if (!n && match.goal[0] == GoalEscort) addSmall(key, SmallMarks + 2, x + 6, y - 11, sum);   // a story mission: the escort's star over its head
      if (cursorSum == c + r && c == cursorC && !aimOn && !lift) addSmall(key, SmallMarks + 4, x + 8, y - 8, sum);   // it hides the cursor: a still arrow over its head. Not over a plane, that flies above the cursor
    }
  for (int i = 0; i < mapHdr.cracks; i++) {   // the cracked walls, or what is left of them
    const uint8_t *p = crackAt(i);
    const int c = p[0], r = p[1] & 31, sum = c + r - s0, x = tileX(c, r), y = tileY(c, r), n = SmallCrack + (p[1] >> 7) * 8 + isFog(c, r) * 4, key = (c + r) * 4 + 1;
    if (unsigned(sum + 1) > 16 || unsigned(c - r - col + 2) > 10) continue;
    const bool gone = kept.broken >> i & 1;
    const int how = flash == CrackFlash + i ? HowFlash : 0;
    addSmall(key, n + gone * 2, x, y, sum, how);
    addSmall(gone ? key : key + 4, n + gone * 2 + 1, x, y, sum + !gone, how);   // the wall's last columns lie over the end of the wall in front
  }
  int under = 0, up = 0;   // the cursor's pictures: a building on its tile hides some of its back half, and on a hill or mountain it lies as high as the building
  for (int i = 0; i < buildingCount; i++) {
    const AWBld &m = mapBlds[i];
    if (m.c + m.r == cursorSum && m.c == cursorC) under = SmallUnder + (m.kind >> 4) * 2, up = liftAt(m.c, m.r);
    if (const int owner = ownerOf(i)) if (!isFog(m.c, m.r)) addSmall((m.c + m.r) * 4 + 1, SmallMarks + owner - 1, tileX(m.c, m.r) + 32, tileY(m.c, m.r) + 7 - liftAt(m.c, m.r), 99);   // the flag at its top right
  }
  if (cursorSum >= 0) for (int i = 0; i < 2; i++)   // in halves. Black and white swap every 10 to 11 pictures
    addSmall(arrowOn ? 0 : cursorSum * 4 + 2, under + i, tileX(cursorC, cursorR), tileY(cursorC, cursorR) + 16 - up, 99, pictureCount * 3 >> 5 & 1 ? HowSwap : 0);
  if (arrowOn) drawArrow();
  return moving;
}
static __attribute__((noinline)) void stepLook(uint32_t moving) {   // one look takes its next step
  for (int i = 0; i < MaxSlots; i++) {
    const int tag = slotTag[i], next = (tag & ~7) | beat();
    if (!(moving >> i & 1) || tag == next || tag == NoTag) continue;   // NoTag: it made room for the list
    runBegin(StripBlock + LookBlocks + (next & 0x3FF), cardRunCount);
    dropSlot(i);
    bring(next, slotClock);
    for (int k = 0; k < thingCount; k++) if (thing(k).tag == tag) thing(k).tag = next;
    return;
  }
}
// The view, from the card. Under an open card (spot) the map is dark and stands still, it is drawn again only when the card changed its shape (cardHit).
static void drawMap() {
  const int step = spot && spot != NoUnit ? beat() : 0;
  static uint8_t shownStep;
  if (spot && !cardHit && !drawAll && camX == shownX && camY == shownY && step == shownStep) { sent(); return; }
  shownStep = step;
  shownX = camX;
  shownY = camY;
  const int slab = (camX - originX + (mapH + 1) * 24) / 48, col = slab * 2 - mapH - 1, s0 = (camY - 28 + 12 * 64) / 12 - 64;
  slabX = originX + col * 24;
  view.shift = camX - slabX;
  view.odd = (s0 - col) & 1;
  view.dim = spot;
  view.bar = barDrawn && !wiping;
  barDrawn = view.bar;
  const int turn = (pictureCount >> 1 & 7) * 4;
  view.march = 0x99990000u >> turn | 0x99990000u << (-turn & 31);
  if (zoneOn()) view.march = view.march / 9 * (selSide ? 15 : 2);   // the light color of the enemy's character
  viewBits(col, s0);
  uint32_t moving = listThings(col, s0);
  gfx_wait();   // from here on the card
  InRoom<Room_map> in;
#ifdef CHSIM
  barIn(false);
#endif
  view.drift = (pictureCount >> 4 & 14) ^ cloudsBack;   // back and forth
  pictureBlock(StripBlock + CloudProgram);
  openRows(mapHdr.slabs + slab, camY);
  litGone();
  stepLook(moving);
  runBegin(rowPlace(camY + clipY0 + TopRows) >> 9, cardRunCount);
  for (int y = camY + clipY0; y < camY + clipY1;) {   // the clip's rows
    const int end = bringThings(y, camY + clipY1);
    if (drawRows(y, end)) { y = end; continue; }
    readBlock(0);   // starts the card anew, or tells that there is none
    listThings(col, s0);
    y = camY + clipY0;
  }
  if (spot && spot != NoUnit) {   // the one the card is about stands in the light, with all that is on it (as in listThings)
    const AWUnit &u = match.units[0][spot - 1];
    const int side = spot > MaxUnits, kind = u.kind(), lift = planeLift(kind), x = unitX(u) - camX, y = unitY(u) - camY;
    auto small = [&](int n, int dx, int dy) { drawThing(SmallTag + n, x + dx, y + dy, 0); };
    unitPic(side * KindCount + kind, (u.facing & 2) * 4 | step, x, y - lift, turned(u.facing));
    if (lift || u.fortified) small(SmallBags + (lift != 0), 0, 15);
    if (u.health < 10) small(SmallHealth + u.health, 18, 16);
    if (capacity(kind)) for (int k = 0, at = 0; (k = cargoAt(side, u.c, u.r, k)) != 255; k++, at += 8) small(SmallMarks + 3, at, 18);
    if (spot == 1 && match.goal[0] == GoalEscort) small(SmallMarks + 2, 6, -11);
  }
  // A building under capture: a bar under its tile's unit, 1 pixel per point left
  for (int i = 0; i < buildingCount; i++) {
    const AWBld &m = mapBlds[i];
    const int points = match.buildings[i].capture, x = tileX(m.c, m.r) - camX, y = tileY(m.c, m.r) - liftAt(m.c, m.r) - camY;
    if (points >= fullCapture(m.kind & 15) || isFog(m.c, m.r) || !inClip(x + 13, y + 35, x + 35, y + 39)) continue;
    fillRect(x + 13, y + 35, points + 2, 4, Black);
    fillRect(x + 14, y + 36, points, 2, spot ? Light : White);
  }
  drawAll = false;
}
