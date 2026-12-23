// Arduwars DX: a turn-based strategy game for the CHGame, the port of Arduwars FX.
// 128x128, 16 colors, 50 pictures a second at most. Maps, pictures and texts lie on the SD card in AWDATA.BIN
// (tools/dxcard.py makes it, card.h says where everything is). The program holds only code and small tables.
// Playable: 2 players on one device. Not here yet: the AI, the story and the music.
#include "Device.h"
#include "Match.h"
#include "MapView.h"
#include "Text.h"
#include "Rules.h"
#include "Turn.h"
#include "SimTest.h"

void setup() {
  chgame.boot();
  dbg::begin("AWDX 0.2");
#ifdef CHSIM
  dbg::hook = testCommand;
#endif
  gfx_begin(GFX_DIV2, GFX_12BPP);
  for (uint8_t i = 0; i < 16; i++) gfx_setPaletteEntry(i, palette[i]);
  chgame.setFrameRate(PicturesPerSecond);
  audio::begin(nullptr, 0);
  cursorShown = true;
}

// The start box on black: CONTINUE while a match is saved, then the maps. Returns the map, or Continue.
// ponytail: a box. The start screen's layers and the menu screen come later.
static uint8_t startBox() {
  scene = AWScene::Black;
  AWText list[8];
  list[0] = TX(LOCA_continue);
  AWText t = TX(mapText);
  uint8_t maps = fxPeek(mapList);
  if (maps > 7) maps = 7;
  for (uint8_t i = 1; i <= maps; i++) { list[i] = t; t += textLength(t) + 1; }
  bool saved = loadMatch() && match.day;   // a finished match is saved with day 0
  int8_t line;
  do line = showBox(TX(LOCA_title), list, ((2 << maps) - 2) | saved); while (line < 0);
  randomState += pictureCount;
  return line ? line - 1 : Continue;
}

// Start box, match, result, start box again.
void loop() {
#ifdef AWCYCLES
  measure();
#endif
  startMatch(startBox());
  while (!winner) {
    drawMap();
    fogWork();
    nextPicture();
    updateTurn();
#ifdef CHSIM
    if (powerOff) { powerOff = false; memset(&match, 0xAA, sizeof match); return; }
#endif
  }
  wipe(false);
  scene = AWScene::Black;
  if (winner != Quit) dialog(winner == 3 ? TX(LOCA_draw) : winner == 1 ? TX(LOCA_p1Wins) : TX(LOCA_p2Wins));
  match.day = 0;   // a finished or given up match: no CONTINUE
  saveMatch();
}
