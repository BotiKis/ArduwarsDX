#pragma once
// Fog of war, as the side whose turn it is sees it (hot seat). 1 bit per tile, 1 = fogged.
// A fogged tile and what stands on it show in their dark colors, every other pixel black. A seen tile beside it fades (rowGround and fadesOf in MapDraw.h, tools/fogedge.py).
// Who sees what: computeFog in Rules.h.

uint8_t *fogBits;   // bit r*32 + c, in the pool behind the map (loadMap)

// Bit i of a bit array, and setting it. Shared calls (noinline).
static __attribute__((noinline)) bool bitAt(const uint8_t *bits, int i) { return bits[i >> 3] >> (i & 7) & 1; }
static __attribute__((noinline)) void setBit(uint8_t *bits, int i) { bits[i >> 3] |= 1 << (i & 7); }
static __attribute__((noinline)) void clearBit(uint8_t *bits, int i) { bits[i >> 3] &= ~(1 << (i & 7)); }
// Unit `from` took the place of unit i in a unit list: its bit moves along, its old place is cleared.
static void moveBit(uint8_t *bits, uint8_t i, uint8_t from) {
  clearBit(bits, i);
  if (bitAt(bits, from)) setBit(bits, i);
  clearBit(bits, from);
}

// Called a lot per picture: kept small and inline. Off the map counts as fog.
static bool isFog(int c, int r) {
  if (unsigned(c) >= mapW || unsigned(r) >= mapH) return true;
  return fogBits[r * 4 + (c >> 3)] >> (c & 7) & 1;
}
