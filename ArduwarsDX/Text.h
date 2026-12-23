#pragma once
// The letters: the first 128 bytes of TinyfontSprite.c (Arduboy-TinyFont), space to underscore. The game prints
// no lower case. The ^ is a pawn (the last 4 low nibbles): the top bar's mark for units that can still act.
const uint8_t TINYFONT_SPRITE[] PROGMEM = {
  0x00, 0xB0, 0x00, 0x00, 0xA1, 0x70, 0xE1, 0x50, 0x96, 0x4F, 0x26, 0x90, 0x0F, 0x1D, 0x07, 0x0C,
  0x00, 0x96, 0x69, 0x00, 0x4A, 0xE4, 0x4A, 0x00, 0x48, 0x44, 0x40, 0x00, 0x80, 0x68, 0x10, 0x00,
  0x0F, 0x99, 0xFB, 0x8F, 0x9D, 0xBD, 0xBB, 0xFB, 0x77, 0xD4, 0xD4, 0xDF, 0x1F, 0x1A, 0x1A, 0xFE,
  0x7F, 0x5D, 0x5D, 0xFF, 0x80, 0x5A, 0x00, 0x00, 0xA0, 0xA4, 0xAA, 0x00, 0x10, 0xBA, 0x34, 0x00,
  0xFF, 0x59, 0x53, 0xF3, 0xFF, 0x9B, 0x9B, 0x9E, 0xFF, 0xB9, 0xB9, 0x96, 0xFF, 0x95, 0x95, 0xD1,
  0x9F, 0xF4, 0x94, 0x0F, 0xFC, 0x29, 0x5F, 0x91, 0xFF, 0x18, 0x38, 0xF8, 0xFF, 0x92, 0x94, 0xFF,
  0xFF, 0x95, 0xD5, 0xF7, 0xBF, 0xB5, 0xDD, 0xD7, 0xF1, 0x8F, 0x81, 0xF1, 0xF7, 0x88, 0xC8, 0xF7,
  0x79, 0xC6, 0x46, 0x79, 0x09, 0xFD, 0x9B, 0x09, 0x01, 0x96, 0xF8, 0x00, 0x8C, 0x8F, 0x8F, 0x8C,
};

uint8_t printY;
uint8_t printGray;   // the letters' gray, black by default. textWhite goes over it
// One Tinyfont letter at printX, printY in black (white with textWhite), then printX moves on. Two letters share 4 bytes,
// one byte per column: the even letter in the low 4 bits, the odd one in the high 4 bits.
static __attribute__((noinline)) void printChar(char c) {
  uint8_t n = c - 32;
  const uint8_t *letter = TINYFONT_SPRITE + uint8_t((n & 0xFE) << 1);   // 4 bytes for 2 letters
  grow(over, printX, printY, printX + 4, printY + 4);
  for (uint8_t x = 0; x < 4; x++) {
    uint8_t bits = letter[x] >> (n & 1) * 4 & 15;
    for (uint8_t y = 0; bits; y++, bits >>= 1)
      if (bits & 1) span(printY + y, int8_t(printX) + x, int8_t(printX) + x + 1, 0, (textWhite ? White : printGray) * 0x11111111u);
  }
  printX += 5;
}

// The health badge of a hurt unit at screen x, y: a black box of 6x7, its inside of 5x6 at the bottom
// right white, the digit in black.
static void drawBadge(int16_t x, int16_t y, uint8_t health) {
  fillRect(x, y, 6, 7, Black);
  fillRect(x + 1, y + 1, 5, 6, White);
  if (x < -6 || x > WIDTH) return;
  printX = x + 2;   // as int8_t: may start off the left edge
  printY = y + 2;
  printChar('0' + health);
}

// The card does not answer or holds no AWDATA.BIN. The only text in the program: the others are on the card.
static void cardError() {
  noClip();
  fillRect(0, 60, WIDTH, 8, Black);
  textWhite = true;
  printX = 12;
  printY = 62;
  for (const char *p = "SD CARD: AWDATA.BIN?"; *p; p++) printChar(*p);
  textWhite = false;
  gfx_flush();
  mapNew = drawAll = true;
}
