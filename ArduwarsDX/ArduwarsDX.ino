// Arduwars DX: a turn-based strategy game for the CHGame, the port of Arduwars FX.
// 128x128, 16 colors, 50 pictures a second at most. Maps, pictures and texts lie on the SD card in AWDATA.BIN
// (tools/dxcard.py makes it, card.h says where everything is). The program holds only code and small tables.
// Not final: the pictures, their colors and the layout of the start screen, the menus and the battle.
// noinline in the code: a function that is smaller shared than copied into its callers, each one measured (inline.py in the workspace's spikes/lean).
// Compiler settings that make the code smaller, for everything below. Together about 550 bytes less than with the first two alone.
// They count only here: a -f setting on the command line does nothing for this code. "no-shrink-wrap" and "no-ira-hoist-pressure" save 112 bytes more, but menus get 1% slower.
#pragma GCC optimize ("no-move-loop-invariants", "no-tree-loop-im", "no-caller-saves", "no-tree-loop-optimize", "no-ssa-phiopt", "no-guess-branch-probability", "no-tree-tail-merge")
#include "Features.h"
#include "Device.h"
#include "Match.h"
#include "MapView.h"
#include "Music.h"
#include "Text.h"
#include "Rules.h"
#include "Turn.h"
#include "AI.h"
#include "Story.h"
#include "Title.h"
#include "SimTest.h"

#ifndef CHSIM
extern "C" void __libc_init_array() {}   // no global object of the game has a constructor. One that gets one: take this line out, else it does not run
#endif
void setup() {
#ifdef CHSIM
  chgame.boot();
  dbg::begin("AWDX 0.3");
  dbg::hook = testCommand;
  gfx_begin(GFX_DIV2, GFX_12BPP);
#else
  chipBegin();
#endif
  scene = AWScene::Black;   // enter() brings the colors
#ifdef CHSIM
  chgame.setFrameRate(PicturesPerSecond);
#else
  roomFrom(Room_always, _always);
#endif
  soundBegin();
  cursorShown = true;
  quiet[1] = 2, aiLevel = 1;   // without a save: the music at 3, the difficulty NORMAL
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
  InRoom<Room_map> in;   // for all the pictures of the match
  while (!winner) {
    if (aiTurn) { aiPlay(); continue; }
    drawMap();
    fogWork();
    nextPicture();
    updateTurn();
#ifdef CHSIM
    if (turnOver) { turnOver = false; endTurn(); }
    if (powerOff) { powerOff = next = false; scene = AWScene::Black; storyWon = wicket = kept.medals[0] = kept.medals[1] = 0; memset(&match, 0xAA, sizeof match); memset(quiet, 0, sizeof quiet); aiLevel = 1; return; }
#endif
  }
  enter(AWScene::Black);
  if (winner != Quit) playTheme(winner < 3 && (match.aiSide == NoAI || winner == 1) ? ThemeWin : ThemeLose);   // the end tune
  if (match.mission) {
    const bool was = ormLocked();
    if (winner == 1) {
      const int bit = 1 << (match.mission - 1);
      storyWon |= bit;
      for (int i = 0; i < kept.easiest; i++) kept.medals[i] |= bit;
    }
    ormNew = was && !ormLocked();
  }
  else if (winner != Quit) results();
  match.day = 0;   // a finished or given up match: no CONTINUE
  saveMatch();
}
#ifndef CHSIM
#include "order.h"   // where the functions lie in the program, about 1,500 bytes (tools/order.py)
#endif
