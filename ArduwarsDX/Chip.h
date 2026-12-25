#pragma once
// The board under the game, CHGame Rev1: screen, buttons and clock, in place of the library's CHGfx and Input (2,800 bytes of program and
// 1,400 of RAM less). The simulator keeps the library. The names are the library's, Device.h renames them so that both can be there.
// Checked by spikes/lean/chip.sh in the workspace: it runs this code and the library's on a model of the chip, the panel and the card.
#ifndef ARDUINO_CHGAME_REV1
#error "Chip.h knows only the pins of CHGame Rev1"
#endif
alignas(4) AW_LAST static uint8_t gfx_fb[GFX_FB_BYTES];
static uint16_t gfx_pal[16], sendColors[16];   // sendColors: 4 bits each of red, green, blue
static uint16_t rowsOut[2 * 128];              // 2 rows of 96 values for the screen, round and round. As the scratch buffer it holds a card block
static volatile uint8_t sendRow;               // the next row to convert, 0: nothing is being sent
constexpr int RowOut = 96, SendEnd = 130;      // row n went out when sendRow is n + 2
static __attribute__((noinline)) void gfx_wait() { while (sendRow) {} }
static inline uint8_t *gfx_chunkScratch() { return (uint8_t *)rowsOut; }

// One row, 4 pixels become 3 values of 16 bits.
RAMFUNC(awRow) static void convertRow(const uint16_t *s, uint16_t *o) {
  for (const uint16_t *end = s + 32; s != end; o += 3) {
    uint32_t w = *s++, b = sendColors[w >> 4 & 15], c = sendColors[w >> 8 & 15];
    o[0] = sendColors[w & 15] << 4 | b >> 8;
    o[1] = b << 8 | c >> 4;
    o[2] = c << 12 | sendColors[w >> 12];
  }
}
// Row `row` of the screen buffer on its way out. The top bar comes over it here (Bar.h).
static __attribute__((noinline)) void sendLine(int row) {
  uint16_t *out = rowsOut + (row & 1) * RowOut;
  uint32_t *line = (uint32_t *)(out + 64);   // the row with the top bar, at the end of its own place: the colors overtake it only at the last value
  const uint32_t *s = (const uint32_t *)(gfx_fb + row * GFX_FB_STRIDE);
  if (row < shut || row >= 128 - shut) {
    const uint32_t c = sendColors[0];
    for (uint16_t *o = out, *end = out + RowOut; o != end; o += 3) { o[0] = c << 4 | c >> 8; o[1] = c << 8 | c >> 4; o[2] = c << 12 | c; }
    return;
  }
  if (barOn && row < BarH) { barLine(row, s, line); s = line; }
  uint32_t *w = (uint32_t *)s;
  const uint32_t left = w[0], right = w[15];
  const bool lines = lineRow(row);
  if (lines) sideLines(row, w);
  convertRow((const uint16_t *)s, out);
  if (lines) { w[0] = left; w[15] = right; }   // nobody else saw it: the game draws when all is sent, and this is an interrupt
}
static void spiIdle() { while (!(SPI1->STATR & 2)) {} while (SPI1->STATR & 0x80) {} }
static __attribute__((noinline)) void spiPut(int v) { spiIdle(); SPI1->DATAR = v; }
static __attribute__((noinline)) void screenBytes(const uint8_t *p) {   // command, count of values | 0x80: a wait follows, values, (wait in 5 ms), 0 ends
  GPIOA->BCR = 1 << 4;
  while (int c = *p++) {
    spiIdle(); GPIOB->BCR = 1 << 4;
    spiPut(c);
    spiIdle(); GPIOB->BSHR = 1 << 4;
    int n = *p++;
    for (int k = n & 127; k; k--) spiPut(*p++);
    if (n & 128) { spiIdle(); delay(*p++ * 5); }
  }
  spiIdle();
}
static __attribute__((noinline)) void gfx_flushAsync() {
  static const uint8_t window[] = { 0x2A, 4, 0, 2, 0, 129, 0x2B, 4, 0, 3, 0, 130, 0x2C, 0, 0 };
  gfx_wait();
  screenBytes(window);
  SPI1->CTLR1 = 0x0B04;            // 16 bits at a time, off and on again
  SPI1->CTLR1 = 0x0B44;
  int row = 0;
  for (; barOn && row < BarH; row++) {   // the rows with the top bar take longer than the wire: one by one, the screen waits
    sendLine(row);
    while (row && DMA1_Channel3->CNTR) {}   // before the first row it is not running, and the count stands still
    DMA1_Channel3->CFGR = 0;
    DMA1_Channel3->MADDR = (uint32_t)(rowsOut + (row & 1) * RowOut);
    DMA1_Channel3->CNTR = RowOut;
    DMA1_Channel3->CFGR = 0x3591;  // once, no interrupt
  }
  sendLine(row);                   // BarH is even: it goes where the DMA starts
  while (row && DMA1_Channel3->CNTR) {}
  sendLine(row + 1);
  DMA1_Channel3->CFGR = 0;
  DMA1_Channel3->MADDR = (uint32_t)rowsOut;
  DMA1->INTFCR = 0xF << 8;         // what the single rows left
  sendRow = row + 2;
  DMA1_Channel3->CNTR = 2 * RowOut;
  DMA1_Channel3->CFGR = 0x35B7;    // round and round, half and full interrupt
}
extern "C" void DMA1_Channel3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
extern "C" void DMA1_Channel3_IRQHandler(void) {   // a row went out: the next but one takes its place
  int r = sendRow;
  DMA1->INTFCR = 0xF << 8;
  if (r < SendEnd - 1) sendLine(r & 127);   // after the last row comes row 0 again: the DMA goes on until the end below, and the screen too starts at the top again
  else if (r == SendEnd - 1) {
    DMA1_Channel3->CFGR = 0;
    spiIdle();
    GPIOA->BSHR = 1 << 4;
    SPI1->CTLR1 = 0x0304;
    SPI1->CTLR1 = 0x0344;
    r = -1;
  }
  sendRow = r + 1;
}
static void gfx_flush() { gfx_flushAsync(); gfx_wait(); }
static void gfx_setPalette(const uint16_t *p, int) {
  gfx_wait();
  for (int i = 0; i < 16; i++) { int c = p[i]; sendColors[i] = (c >> 4 & 0xF00) | (c >> 3 & 0xF0) | (c >> 1 & 15); }
}
static __attribute__((noinline)) void chipBegin() {
  static const uint8_t start[] = {
    0x01, 0x80, 30, 0x11, 0x80, 51,
    0xB1, 3, 5, 0x3A, 0x3A, 0xB2, 3, 5, 0x3A, 0x3A, 0xB3, 6, 5, 0x3A, 0x3A, 5, 0x3A, 0x3A, 0xB4, 1, 7,
    0xC0, 3, 0xA2, 2, 0x84, 0xC1, 1, 0xC5, 0xC2, 2, 0x0A, 0, 0xC3, 2, 0x8A, 0x2A, 0xC4, 2, 0x8A, 0xEE, 0xC5, 1, 0x0E,
    0x20, 0, 0x36, 1, 0xC8,
    0xE0, 16, 0x02, 0x1c, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2d, 0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10,
    0xE1, 16, 0x03, 0x1d, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10,
    0x13, 0x80, 2, 0x3A, 1, 3, 0 };
  static const uint8_t on[] = { 0x29, 0x80, 20, 0 };
  RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC | RCC_APB2Periph_SPI1;
  RCC->AHBPCENR |= RCC_AHBPeriph_DMA1;
  GPIOA->BSHR = 1 << 4;
  GPIOB->BSHR = 0x19DB;            // pull-ups of the buttons, card and screen data line high, screen reset high. The light (PB9) stays off
  GPIOC->BSHR = 9;
  GPIOA->CFGLR = 0xB4B34444;
  GPIOB->CFGLR = 0x88433488;
  GPIOB->CFGHR = 0x44438438;
  GPIOC->CFGLR = 0x44448448;
  SPI1->CTLR1 = 0x0344;            // master, 24 MHz, 8 bits
  SPI1->CTLR2 = 2;                 // DMA sends
  DMA1_Channel3->PADDR = (uint32_t)&SPI1->DATAR;
  DMA1_Channel3->MADDR = (uint32_t)rowsOut;
  NVIC_EnableIRQ(DMA1_Channel3_IRQn);
  delay(5);  GPIOB->BCR = 1 << 12;
  delay(20); GPIOB->BSHR = 1 << 12;
  delay(150);
  screenBytes(start);
  // the screen's own color table: 32 red, 64 green, 32 blue
  spiIdle(); GPIOB->BCR = 1 << 4; spiPut(0x2D); spiIdle(); GPIOB->BSHR = 1 << 4;
  for (int i = 0; i < 128; i++) { int k = i < 32 ? i : i < 96 ? i - 32 : i - 96; spiPut(k < 16 ? k << 2 | k >> 2 : 0x3F); }
  gfx_flush();
  screenBytes(on);
  spiIdle(); GPIOA->BSHR = 1 << 4;
  GPIOB->BSHR = 1 << 9;
}
// Smaller than the ones of the C library, which are unrolled (290 bytes).
extern "C" __attribute__((used, noinline, optimize("no-tree-loop-distribute-patterns"))) void *memcpy(void *to, const void *from, size_t n) {
  uint8_t *d = (uint8_t *)to;
  const uint8_t *s = (const uint8_t *)from;
  if (!((uintptr_t(d) | uintptr_t(s)) & 3)) for (; n > 3; n -= 4, d += 4, s += 4) *(uint32_t *)d = *(const uint32_t *)s;
  for (; n; n--) *d++ = *s++;
  return to;
}
extern "C" __attribute__((used, noinline, optimize("no-tree-loop-distribute-patterns"))) void *memset(void *to, int v, size_t n) {
  for (uint8_t *d = (uint8_t *)to; n; n--) *d++ = v;
  return to;
}
extern "C" volatile uint64_t msTick;   // the core counts it up
static uint32_t now() { return *(volatile uint32_t *)&msTick; }
static __attribute__((noinline)) uint8_t readButtons() {
  int b = ~GPIOB->INDR, c = ~GPIOC->INDR;
  return (b >> 11 & 1) | (b >> 5 & 2) | (b & 3) << 2 | (c << 1 & 16) | (c & 1) << 5 | (b >> 2 & 64) | (b & 128);   // A B UP DOWN LEFT RIGHT START SELECT
}
// Moves rows y up to y + h of the screen buffer by dx, dy pixels. What it uncovers is drawn anew by the caller.
RAMFUNC(awScroll) static void gfx_scroll(int y, int h, int dx, int dy) {
  int step = dy > 0 ? -1 : 1, end = y + h, r = dy > 0 ? end - 1 : y, turn = (-dx & 7) * 4, far = -dx >> 3;
  for (; h; h--, r += step) {
    int s = r - dy;
    if (s < y || s >= end) continue;
    uint32_t *to = (uint32_t *)gfx_fb + r * 16;
    const uint32_t *from = (const uint32_t *)gfx_fb + s * 16;
    int i = dx > 0 ? 15 : 0, on = dx > 0 ? -1 : 1;
    for (int n = 16; n; n--, i += on) {
      int j = i + far;
      uint32_t v = uint32_t(j) < 16 ? from[j] >> turn : 0;
      if (turn && uint32_t(j + 1) < 16) v |= from[j + 1] << (32 - turn);
      to[i] = v;
    }
  }
}
#undef gfx_chunkScratch
uint8_t *gfx_chunkScratch() { return (uint8_t *)rowsOut; }
#define gfx_chunkScratch awScratch
