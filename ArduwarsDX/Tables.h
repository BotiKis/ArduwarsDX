#pragma once
// The number tables lie on the card, not in the program (user, 2026-12-25: the flash is for code). tools/dxcard.py reads them from their headers
// (Tables in it) and puts them into the block TablesBlock, loadTables brings them into RAM once, at the start.
// Each header still holds its table: change it there, then run dxcard.py. The line `#define NAME tables.NAME` under it makes the game take the one from
// the card, so the compiler leaves the header's out of the program. The simulator compares the two (checkTables, SimTest.h).
struct AWInstrument { uint8_t width, volume, sustain, decay, kind, chord; };   // decay: volume lost per 8 ms. chord: two steps in half tones
constexpr uint8_t Kinds = 21;   // as KindCount (Match.h)
struct AWTables {   // in the order of dxcard.py, the ones with 16 bits first
  AWInstrument instruments[19];
  uint8_t attackTable[Kinds][10], unitStats[Kinds][3], unitSounds[Kinds], unitMove[Kinds], unitPrice[Kinds], unitSight[Kinds], shopOrder[Kinds];
};
static_assert(sizeof(AWTables) == TablesSize, "a table changed: run tools/dxcard.py");
AW_LAST static AWTables tables;
#ifndef CHSIM
AW_LAST static uint32_t rowProgram[(RowProgramSize + 3) / 4];   // RowUnpack.h, in the block behind them
#endif
static void loadTables() {
  memcpy(&tables, cardBlock(TablesBlock), sizeof tables);
#ifndef CHSIM
  memcpy(rowProgram, cardBlock(TablesBlock + 1), sizeof rowProgram);
#endif
}

