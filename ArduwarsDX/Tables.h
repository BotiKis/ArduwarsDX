#pragma once
// The number tables lie on the card, not in the program (user, 2026-12-25: the flash is for code). tools/dxcard.py reads them from their headers
// (Tables in it) and puts them into the block TablesBlock, loadTables brings them into RAM once, at the start.
// Each header still holds its table: change it there, then run dxcard.py. The line `#define NAME tables.NAME` under it makes the game take the one from
// the card, so the compiler leaves the header's out of the program. The simulator compares the two (checkTables, SimTest.h).
struct AWInstrument { uint8_t width, volume, sustain, decay, kind, chord; };   // decay: volume lost per 8 ms. chord: two steps in half tones
constexpr uint8_t Kinds = 19;   // as KindCount (Match.h)
struct AWTables {   // in the order of dxcard.py, the ones with 16 bits first
  AWPicture morePictures[sizeof ::morePictures / sizeof(AWPicture)];
  uint16_t charTints[8][2];
  int16_t fogSpots[12];
  AWBox topBoxes[32];
  AWInstrument instruments[19];
  uint8_t attackTable[Kinds][4], unitStats[Kinds][3], effects[38], unitMove[Kinds], unitPrice[Kinds], unitSight[Kinds], shotOf[Kinds], shopOrder[Kinds];
};
static_assert(sizeof(AWTables) == TablesSize, "a table changed: run tools/dxcard.py");
AW_LAST static AWTables tables;
static void loadTables() {
  memcpy(&tables, cardBlock(TablesBlock), 512);
  memcpy((uint8_t *)&tables + 512, cardBlock(TablesBlock + 1), sizeof tables - 512);
}
#define morePictures tables.morePictures
#define charTints tables.charTints
#define topBoxes tables.topBoxes
