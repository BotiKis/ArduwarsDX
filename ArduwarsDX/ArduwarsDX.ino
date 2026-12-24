// Arduwars DX: a turn-based strategy game for the CHGame, the port of Arduwars FX.
// 128x128, 16 colors, 50 pictures a second at most. Maps, pictures and texts lie on the SD card in AWDATA.BIN
// (tools/dxcard.py makes it, card.h says where everything is). The program holds only code and small tables.
// Not final: the pictures, their colors and the layout of the start screen, the menus and the battle.
// Compiler settings that make the code smaller, for everything below. Together about 500 bytes less than with the first two alone.
#pragma GCC optimize ("no-move-loop-invariants", "no-tree-loop-im", "no-caller-saves", "no-tree-loop-optimize", "no-ssa-phiopt", "no-guess-branch-probability")
#include "Device.h"
#include "Match.h"
#include "MapView.h"
#pragma GCC push_options   // the mixer runs 1,000 times a second: it stays fast
#pragma GCC optimize ("move-loop-invariants", "tree-loop-im")
#include "Music.h"
#pragma GCC pop_options
#include "Text.h"
#include "Rules.h"
#include "Turn.h"
#include "AI.h"
#include "Story.h"
#include "Title.h"
#include "SimTest.h"

void setup() {
  chgame.boot();
  dbg::begin("AWDX 0.3");
#ifdef CHSIM
  dbg::hook = testCommand;
#endif
  gfx_begin(GFX_DIV2, GFX_12BPP);
  scene = AWScene::Black;   // enter() brings the colors
  chgame.setFrameRate(PicturesPerSecond);
  soundBegin();
  cursorShown = true;
}


// Start screen and menu, match, result, start screen again. After a story mission the continent instead.
void loop() {
#ifdef AWCYCLES
  measure();
#endif
  static bool next;   // a story mission was played
#ifdef AWWON
  if (!storyWon) storyWon = AWWON;   // test: missions won
#endif
  uint8_t map = titleScreens(next);
  next = false;
  enter(AWScene::Black);
  startMatch(map);
  next = match.mission;
  while (!winner) {
    if (aiTurn) { aiPlay(); continue; }
    drawMap();
    fogWork();
    nextPicture();
    updateTurn();
#ifdef CHSIM
    if (turnOver) { turnOver = false; endTurn(); }
    if (powerOff) { powerOff = next = false; scene = AWScene::Black; storyWon = 0; memset(&match, 0xAA, sizeof match); return; }
#endif
  }
  enter(AWScene::Black);
  if (winner != Quit) playTheme(winner < 3 && (match.aiSide == NoAI || winner == 1) ? ThemeWin : ThemeLose);   // the end tune
  if (match.mission) { if (winner == 1) storyWon |= 1 << (match.mission - 1); }
  else if (winner != Quit) results();
  match.day = 0;   // a finished or given up match: no CONTINUE
  saveMatch();
}
