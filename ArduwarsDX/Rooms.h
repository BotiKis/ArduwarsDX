#pragma once
// Parts of the program that wait on the card. All of the game is too much for the program memory, but its parts never run all at once: what draws the map,
// the start screen, the menus, the battle, each step of the computer's thinking. One place in RAM, the room, holds the part that runs now. The card has them
// behind the game's data (from RoomBlock on), tools/board.py builds the program for the board and puts them there. To change one takes about 1.5 ms.
//   ROOM(part, name)   in front of a function: it belongs to that part. Only functions of the same part call it. Also in front of a small table that only they use.
//   DOOR(part, result, name, (parameters), (arguments))   in front of a function nameIn of a part. `name` is its door for all the others: it brings the part, calls
//     nameIn and then brings back the part that was there.
//   InRoom<Room_part> in;   the same for the rest of a block. Whatever draws many pictures of the map one after the other holds the map's part so, else each picture changes it twice.
// tools/board.py stops when a part's function is called where its part may not be there. The simulator has room for all: there these words do nothing.
// A new part: its name in the list below, that is all.
enum Room : uint8_t { Room_none, Room_always, Room_map, Room_start, Room_menu, Room_battle, Room_goal, Room_score, Room_shop, Room_skill, Room_story, Room_turn, Room_hack, RoomsEnd };
// always: the fast routines that every screen needs. They come once, at the start.
#ifdef CHSIM
#define ROOM(part, name)
template <int part> struct InRoom { InRoom() {} ~InRoom() {} };
#else
#ifndef ROOMS_ID
#error "build with tools/board.py: it puts parts of the program on the card"
#endif
#define ROOM(part, name) __attribute__((section(".room." #part "." #name), noinline))
constexpr int RoomBlocks = 8, RoomBytes = 508;   // blocks on the card for each part, bytes of the part in each. The 4 in front of them: ROOMS_ID, and 1 when one more block comes
extern "C" uint8_t _always[], _room[], _roomEnd[];   // the places in RAM (tools/board.py)
#ifdef ARDUINO_CHGAME_REV1
constexpr uint32_t RoomsAt = RoomBlock;
#else   // each board has its own parts, both sets lie in the one card file (BOARDS in tools/board.py)
constexpr uint32_t RoomsAt = RoomBlock + (RoomsEnd - 1) * RoomBlocks;
#endif
static uint8_t roomHas;
static __attribute__((noinline)) void roomFrom(int part, uint8_t *to) {
  const uint8_t *b;
  uint32_t n = RoomsAt + (part - 1) * RoomBlocks;
  do {
    while ((*(const uint32_t *)(b = cardBlock(n)) ^ ROOMS_ID) > 1) { cardError(); scratch(); }   // the card file of another build: no part of it would run
    memcpy(to, b + 4, min(int(_roomEnd - to), RoomBytes));
    to += RoomBytes;
    n++;
  } while (*b & 1);
}
static __attribute__((noinline)) void roomIs(int part) { if (part && part != roomHas) roomFrom(roomHas = part, _room); }
template <int part> static __attribute__((noinline)) void roomBring() { roomIs(part); }   // a function for each part: tools/board.py knows by it who brings what
template <int part> struct InRoom {
  const uint8_t was;
  __attribute__((always_inline)) InRoom() : was(roomHas) { roomBring<part>(); }
  __attribute__((always_inline)) ~InRoom() { roomIs(was); }
};
#endif
#define DOOR(part, result, name, parameters, arguments) \
  ROOM(part, name##In) static result name##In parameters; \
  static __attribute__((noinline)) result name parameters { InRoom<Room_##part> in; return name##In arguments; }
