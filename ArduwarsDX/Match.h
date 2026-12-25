#pragma once
// The state of a running match, in one compact block.
// Everything that never changes during a match (terrain, building places and kinds) comes from the SD card.

// Switches. A byte each: a bit in a shared byte costs more program than it saves in RAM on this chip.
bool textWhite;     // the title screens print white on black
bool arrowOn;       // draw the arrow
bool mapChanged;    // set when units or owners change: the draw list is made again
bool cursorShown;   // false while a walk or a box shows
bool aiTurn;        // the AI plays the side whose turn it is
bool rangeOn;       // draw the range
bool walking;
bool unloading;     // the selected unit gets out of a carrier: one tile, then it waits
uint8_t selSide;   // the selected unit's side
uint8_t printX;    // where the next letter goes

constexpr uint8_t MaxUnits = 24;      // per side
constexpr uint8_t MaxBuildings = 48;  // per map, all owners
constexpr uint8_t MaxMapSize = 32;    // width and height
constexpr uint8_t NoAI = 2;
constexpr uint8_t VsAI = 128;       // titleScreens: the map + VsAI for 1 PLAYER
constexpr uint8_t Continue = 255;   // titleScreens: CONTINUE, the saved match
constexpr uint8_t StoryMission = 64;  // titleScreens: StoryMission + mission index, a story mission (Story.h)

enum class AWOwner : uint8_t { Neutral, Player1, Player2 };

// Unit kinds, game order: 0-2 infantry, 3-9 vehicles, 10-13 planes, 14-17 ships, then the BULWARK. AIRLIFT, LANDER, GUNBOAT
// and BULWARK new in Arduwars FX. The BULWARK walks like infantry but is not one (moveClass, canBoard, the workshop's shop).
constexpr uint8_t FirstPlane = 10, FirstShip = 14, KindCount = 19;
constexpr uint8_t Assist = 4, Airlift = 13, Lander = 16, Bulwark = 18;
static_assert(KindCount <= 24, "the attack table has 24 bits, the draw list 5 kind bits");

// 8 bytes per unit, so that unit i is a shift away and every field a plain load. The card has them packed in 4 bytes, the save in 3 (unpack).
// Room for 24 kinds: a 20th and more go into unitMove, unitPrice, unitSight, unitStats and attackTable (Rules.h),
// the art tools (unit sheets in groups of 8), tools/mapconv.py and the Map Builder. Planes and ships move up then:
// check the kind numbers in Airlift and in Battle.h's idle step.
struct AWUnit {
  uint8_t c, r;           // grid column and row
  uint8_t type;           // the unit kind
  uint8_t health;
  uint8_t facing;         // 0 front-right, 1 front-left, 2 back-left, 3 back-right: the step order of pathDir
  uint8_t moved, fortified;
  uint8_t seen : 1;       // an enemy unit the AI has seen this turn
  uint8_t high : 1;       // on a mountain or a building: sees 1 farther (setHigh in Rules.h)
  uint8_t kind() const { return type; }
};
// a: column 5 bits, moved, fortified, seen. b: row 5 bits, high, facing 2 bits.
static __attribute__((noinline)) void unpack(AWUnit &u, int a, int b, int type, int health) {
  u.c = a & 31;
  u.moved = a >> 5 & 1;
  u.fortified = a >> 6 & 1;
  u.seen = a >> 7;
  u.r = b & 31;
  u.high = b >> 5 & 1;
  u.facing = b >> 6;
  u.type = type;
  u.health = health;
}

// 1 byte per building. Building i is building i of the map on the SD card.
// Building kinds (map order): 0 HQ, 1 City, 2 Workshop, 3 Airport, 4 Shipyard, 5 Lab. The shops are 2-4.
constexpr uint8_t Lab = 5;
static bool isShop(uint8_t kind) { return uint8_t(kind - 2) < 3; }
struct AWBuilding {
  uint8_t owner : 2;      // AWOwner
  uint8_t capture : 6;    // capture points left
};

// Capture points, from Arduwars 1.1: infantry take their health off each turn they capture.
static uint8_t fullCapture(uint8_t kind) { return kind ? 15 : 20; }

struct AWMatch {
  uint8_t map;            // index in the map list
  uint8_t day;
  uint8_t side;           // whose turn: 0 player 1, 1 player 2
  uint8_t aiSide;         // the side the AI plays in 1 PLAYER, NoAI in hot seat
  uint16_t money[2];      // in hundreds: 10 shows as 1000
  int16_t viewX[2], viewY[2];   // each side's camera when its turn ended
  uint8_t unitCount[2];
  AWUnit units[2][MaxUnits];
  // Units inside a carrier, one bit per unit. They keep the carrier's tile (MapView.h: inside, loadOf).
  uint8_t cargo[2][(MaxUnits + 7) / 8];
  AWBuilding buildings[MaxBuildings];
  uint8_t mission;        // story mode: the mission 1-16, 0 none
  uint8_t goal[3];        // the win condition: a Goal, then the day or the goal's tile (Take, Escort)
  uint16_t goalLine;      // the text number of the line that tells it (maps other than story missions), 0 none
};

AWMatch match;
// The characters of a match outside the story: who leads each side (0 none), the charge of the skill (full at 6), and until that side's next turn
// the unit that gave SIGNAL (its number + 1, the enemy sees it) and if the skill is on. In the save behind the match.
enum : uint8_t { NoLead, Mira, Pip, Branka, Vree, Twins, Orm, Sable, Tomas };
constexpr uint8_t SkillUsed = 128, SignalLost = 127;   // of signal: the unit is gone
struct AWLeads { uint8_t who[2], charge[2], signal[2]; };
AWLeads leads;
static __attribute__((noinline)) int skillOn(int side) { return leads.signal[side] & SkillUsed ? leads.who[side] : 0; }
constexpr uint8_t Levels = 5;
uint8_t quiet[4] = { 0, 2, 0, 0 };   // the options: how much is taken off the volume, the music, the effects, the menus' beeps, 0 to Levels (silent). In the save too
uint16_t storyWon;   // story mode: the won missions (up to 16), a bit each, in their own save block (progress, ArduwarsFX.ino)

// A story mission's record on the card (storyMissions, tools/story.py).
enum : uint8_t { MisMap, MisGoal, MisNeeds = 4, MisX, MisY, MisCam, MisName = 9, MisBefore = 11, MisAfter = 13, MisNeedsHigh = 15, MissionSize = 16 };
enum : uint8_t { GoalHQ, GoalDays, GoalTake, GoalEscort, GoalDestroy };   // as tools/story.py. Destroy: no code, every match ends so
