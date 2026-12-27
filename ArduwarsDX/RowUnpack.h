// A row of a map as the card has it (packRow in tools/dxcard.py) -> its 34 words (slabs there). Returns where the row ends.
// 3 bytes, a bit for each 8 pixels, the first ones highest: 1 they follow, 0 they are the same as the ones left of them. Then one for "something stands up here" and one for "clouds come".
// 8 pixels: a byte with 2 colors, the higher one high, and a byte that says which pixels have it (bits 0 4 1 5 2 6 3 7), not there when both are the same.
// The higher one low: all 8 as they are, 4 bytes. What stands up: for each column of 24 pixels a bit if there is something and a bit if one sees through, 3 bytes with a bit
// for each 8 pixels that are not the same as the ones left of them, for each of those 2 bytes.
// The chip has this program from the card (rowunpack in tools/dxcard.py, loadTables), so it takes no program memory: it must be one function that uses nothing else.
// After a change here run tools/dxcard.py.
extern "C" const uint8_t *rowUnpack(const uint8_t *at, uint32_t *to) {
  uint32_t f = at[0] << 8 | at[1] << 16 | uint32_t(at[2]) << 24, v = 0;
  at += 3;
  uint32_t *const end = to + 22;
  do {
    if (int32_t(f) < 0) {
      const uint32_t p = *at++, low = p & 15;
      const int more = int(p >> 4) - int(low);
      if (more < 0) for (int i = 4; i; i--) v = v >> 8 | uint32_t(*at++) << 24;
      else {
        v = low * 0x11111111;
        if (more) { uint32_t m = *at++; m |= m << 7; m |= m << 14; v += (m & 0x11111111) * more; }
      }
    }
    f <<= 1;
    *to++ = v;
  } while (to != end);
  const uint32_t clouds = to[11] = f >> 30 & 1;
  if (int32_t(f) < 0) {   // else nobody looks at the others
    const uint32_t some = at[0], through = at[1];
    uint32_t a = 0, b = 0, has = some | through, more = at[2] | at[3] << 8 | at[4] << 16;
    at += 5;
    for (uint8_t *o = (uint8_t *)to; has; has >>= 1, o += 3) for (int i = 3; i; i--, o++, more >>= 1) if (has & 1) {
      if (more & 1) { a = *at++; b = *at++; }
      o[0] = a; o[3] = b;
    }
    uint8_t *const o = (uint8_t *)(to + 11);   // the last column, only 8 pixels wide, wrote over these
    o[0] = clouds; o[2] = some; o[3] = through;
  }
  return at;
}
