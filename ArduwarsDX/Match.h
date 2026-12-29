#pragma once
// The state of a running match, in one compact block.
// Everything that never changes during a match (terrain, building places and kinds) comes from the SD card.

// Switches. A byte each: a bit in a shared byte costs more program than it saves in RAM on this chip.
bool textWhite;     // the title screens print white on black
bool arrowOn;       // draw the arrow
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

// Unit kinds in the shop's order (user, 2026-12-27): 0-4 foot-units (SOLDIER, MECH, SPECOPS, BULWARK, MORTAR), 5-12 vehicles (SCOUT, RAM, ASSIST, TANK, BIGTANK, ARTILLERY,
// ROCKET, MISSILES), 13-16 planes (HELI, FIGHTER, BOMBER, AIRLIFT), 17-20 ships (CRUISER, BATTLESHIP, LANDER, GUNBOAT).
// The map files keep their own numbers, a new unit at the end: MapKinds in tools/mapconv.py turns them into these.
constexpr uint8_t FirstVehicle = 5, FirstPlane = 13, FirstShip = 17, KindCount = 21;
constexpr uint8_t Bulwark = 3, Mortar = 4, Scout = 5, Ram = 6, Assist = 7, Airlift = 16, Lander = 19;
static_assert(KindCount <= 24, "the draw list has 5 kind bits");

// 8 bytes per unit, so that unit i is a shift away and every field a plain load. On the card and in the save they are the same.
// Room for 24 kinds. A new one goes to its place in unitMove, unitPrice, unitSight, unitStats and attackTable (Rules.h), its name into LOCA_kinds, its pictures
// into the unit sheets, all in the same order, and to the end of MapKinds (tools/mapconv.py) and of the Map Builder's UNITS. SaveVersion (Turn.h) goes up.
struct AWUnit {
  uint8_t c, r;           // grid column and row
  uint8_t type;           // the unit kind
  uint8_t health;
  uint8_t facing;         // 0 front-right, 1 front-left, 2 back-left, 3 back-right: the step order of pathDir
  uint8_t moved, fortified;
  uint8_t seen : 1;       // an enemy unit the AI has seen this turn
  uint8_t high : 1;       // on a mountain or a building: sees 1 farther (setHigh in Rules.h)
  uint8_t signaled : 1;   // the enemy sees it until its side's next turn
  uint8_t kind() const { return type; }
};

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

// The characters: who leads each side (0 none), the charge of the skill (full at FullCharge), and until that side's next turn
// if a unit gave SIGNAL (which ones: signaled in AWUnit) and if the skill is on. In the save behind the match.
enum : uint8_t { NoLead, Mira, Pip, Branka, Vree, Twins, Orm, Sable, Tomas, Wicket };
constexpr int Leads = 9;   // Wicket is the secret one
constexpr uint8_t SkillUsed = 128, SignalGiven = 1;   // of signal
struct AWLeads { uint8_t who[2], charge[2], signal[2]; };
struct AWKept { AWMatch match; AWLeads leads; uint8_t quiet[4]; uint16_t storyWon; uint8_t aiLevel, undone : 1, talkDay : 7; uint16_t broken; uint8_t wicket, easiest; uint16_t medals[2]; } kept;   // all that the save holds, as it is
// quiet, the options: how much is taken off the volume, the music, the effects, the menus' beeps, 0 to Levels (silent). storyWon: the won missions, a bit each.
// aiLevel, the difficulty: how well the computer thinks (dials in AI.h), 0 Easy, 1 Normal, 2 Hard. undone: 1 once this match had an UNDO TURN.
// broken: the cracked walls that were shot, a bit each (crackAt in MapView.h).
// easiest: the lowest difficulty this match has seen. medals: the missions won with it at Normal or more, and at Hard, a bit each. Won and in neither: Easy.
// wicket: 1 once the Konami code in the options has found the secret character.
// talkDay: from this day on a leader may say something again (talk in Leads.h). The two share a byte.
#define match kept.match
#define leads kept.leads
#define quiet kept.quiet
#define storyWon kept.storyWon
#define aiLevel kept.aiLevel
#define undone kept.undone
#define wicket kept.wicket
static_assert(MissionCount <= 16, "a bit each in storyWon");
static bool hasWicket() { return wicket; }
static bool ormLocked() { return !(storyWon >> (MissionCount - 1) & 1); }   // the last mission is not won: nobody picks him, his place in the picker is dark
static __attribute__((noinline)) int skillOn(int side) { return leads.signal[side] & SkillUsed ? leads.who[side] : 0; }
constexpr uint8_t Levels = 5;

// A story mission's record on the card (storyMissions, tools/story.py).
enum : uint8_t { MisMap, MisGoal, MisNeeds = 4, MisX, MisY, MisCam, MisName = 11, MisBefore = 13, MisAfter = 15, MisNeedsHigh = 17, MissionSize = 18 };   // MisCam: the camera on its spot, x and y, 2 bytes each
enum : uint8_t { GoalHQ, GoalDays, GoalTake, GoalEscort, GoalDestroy };   // as tools/story.py. Destroy: no code, every match ends so
