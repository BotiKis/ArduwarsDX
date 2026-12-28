# How the code works

Arduwars DX is a turn-based strategy game for the CHGame. It is written in C++ for Arduino. It grew out of
Arduwars FX, the game for the Arduboy FX, and many files still have the same names and jobs.
Start reading in [ArduwarsDX.ino](ArduwarsDX/ArduwarsDX.ino).

## The folders

| Folder or file | What is in it |
|---|---|
| [ArduwarsDX/](ArduwarsDX) | The game's code. |
| [Assets/](Assets) | What the game is made from: pictures, maps, the story, the music. |
| [tools/](tools) | Python scripts that turn `Assets/` into the file for the SD card. The main one is [dxcard.py](tools/dxcard.py). [board.py](tools/board.py) builds the program for the CHGame. |
| [play.sh](play.sh) | Builds the game and opens it in the CHGame simulator. Makes the card file again if something in it changed. |
| [MapBuilder/](MapBuilder/README.md) | A web page to paint your own maps. |
| [Manual/](Manual) | The player's manual (PDF). |
| [ArduwarsFX/](ArduwarsFX) | The code of Arduwars FX. The DX still takes its words on screen from here, [loca.txt](ArduwarsFX/fxdata/loca.txt), but not map names, goals or story. |
| [run.sh](run.sh), [ArduinoIDE/](ArduinoIDE/README.md) | How to build Arduwars FX. |

## How the game runs

```
 switch on                         ArduwarsDX.ino   setup()
     |
     v
 start screen and menu  <----+     Title.h          titleScreens()   (story map: Story.h)
     |                       |
     v                       |
 new match or saved match    |     Turn.h           startMatch()
     |                       |
     v                       |
 next turn  <-------+        |     Turn.h           startTurn(): save, get money
     |              |        |
 a player plays     |        |     Turn.h           updateTurn()
   or the computer  |        |     AI.h             aiPlay()
     |              |        |
 winner? -- no -----+        |
     | yes                   |
     v                       |
 result screen  -------------+     Title.h          results()
```

A story mission has no result screen. It goes back to the story map. If you give up, there is none too.

**One round of the main loop.** While a player plays, the game draws the map, works a little on the fog, sends the
picture to the screen, reads the buttons and thinks. It does this up to 50 times a second. The thinking must be
short, or the picture comes late. So the computer player thinks in small pieces and shows a picture in between.

**The computer player.** Each unit gives points to every tile it can reach and takes the best one. It only knows the
enemy units that its own units and buildings see. Easy, Normal and Hard are three rows of numbers in
[AI.h](ArduwarsDX/AI.h). They change how well it thinks, never its money, its luck or what it sees.

**The map lists.** VS AI and VS PLAYER each have their own list. A map says in its file where it shows
(`onePlayer`, `twoPlayer`) and in which category. [mapconv.py](tools/mapconv.py) sorts each list by category, then by
name. A map without a category goes last, under OTHER. In the map picker LEFT and RIGHT go to the next category.

**The save.** The game saves at the start of each turn, into the file `AWSAVE.BIN` on the SD card. The file has room
for two saves, written in turn. If the power goes in the middle of one, the other is still good.

**The menus are finished pictures.** The strips, bands and shop panels lie on the card with their words and moving
lines already in them. For the main menu, the options and the results, a list on the card also says which button leads
to which picture ([nets.py](tools/nets.py)). `walk()` in [Title.h](ArduwarsDX/Title.h) follows it.

## How the map is drawn

The game keeps no finished map in memory. It makes every picture of the map new, from the SD card, one row of pixels
after the other. So a picture is about the same work if the map stands still, moves or changes.

**Before the game.** [mapconv.py](tools/mapconv.py) paints each map as one big picture: ground, roads, buildings and
sea. [dxcard.py](tools/dxcard.py) cuts it into upright strips and packs them. The section "How the data is packed"
below says how.

**Where a tile goes.** The map is a field of diamonds, each 48 pixels wide and 24 high. Tile (column c, row r)
sits at x = (c - r) * 24 and y = (c + r) * 12 on the map picture. The camera is the part of the picture you
see. The D-pad moves it 2 pixels each picture, 4 while you hold A. The cursor is the tile a little under the middle
of the screen. While you pick a target, it stands on the enemy's tile.

**First the lists, then the rows.** `drawMap()` in [MapDraw.h](ArduwarsDX/MapDraw.h) makes each picture like this:

```
 1 notes which tiles in view have fog and which are in the move range     viewBits()
 2 lists what stands on the map: units, flags, cursor, arrow, numbers     listThings()
 3 starts to read the map's strip from the card                           runBegin()
 4 brings the pictures that the next rows need into memory                bringThings()
 5 makes the rows, from top to bottom                                     drawRows()
```

The card sends one block after the other. While a block comes in, the game makes rows from it. It does not wait for
the whole picture.

**One row.** Each row goes through these steps, then it is copied into the screen's memory:

```
 1 unpack the row                              RowUnpack.h
 2 lay the clouds over it                      rowClouds()
 3 darken the tiles in the fog, draw the       rowGround()
   outline of the move range
 4 lay units, flags and the cursor over it,    rowThings()
   from the back to the front
```

**What hides a unit.** Trees, mountains and buildings are tall, and a unit behind one must be partly hidden. So each
pixel of the map has a small number: how far in front the thing stands that it belongs to. A unit's pixel only shows
if nothing in front of it stands there. The same numbers let the fog darken a tree as a whole, also where it
reaches over the next tile.

**The fog.** The map has 16 colors: 8 normal ones and a dark partner for each. To darken a pixel, the game
changes one bit. In the fog every second pixel is dark and the others are black. The fog is one bit per tile, for the
player whose turn it is. Against the computer it is always yours.

**The fog's edge.** It has round corners and fades over two thirds of the last tile you see: first the colors get dark,
then the black dots come. A tile in the fog stays all fog, so a light spot always means that you see that tile. The fade
of each side and corner of a tile lies ready as dots in [FogEdge.h](ArduwarsDX/FogEdge.h), made by
[fogedge.py](tools/fogedge.py). The game looks at the tiles around (`fadesOf()`) and lays the right ones over each other. A tile with
trees, a mountain or a building fades only a little, at its two front sides, so nothing tall is ever cut.

**The clouds.** Some maps have clouds that drift over everything. They cover only some of the pixels, so you see what is
under them. Your own units push them aside: around each one the clouds have a hole.

**The top bar.** It stays in the screen's memory. The map leaves its pixels alone, and the game paints it again only when
it changed.

**Small things.** Each unit has 8 idle steps, but only one unit picture takes its next step in each picture, because every
new one must come from the card. A plane is drawn 14 pixels higher, with a shadow on its tile. The glints on the sea
are not in the map: the game puts them into the finished picture before it is sent, and takes them out again after.
The story map is drawn from strips too.

**Pictures at hand.** The pictures of units and small things that were just used stay in a part of the working memory, the
cache. When it is full, the one that is needed last goes. If more different units stand side by side than fit, the
game draws the rows in several runs.

## The code files

| File | Its job |
|---|---|
| [ArduwarsDX.ino](ArduwarsDX/ArduwarsDX.ino) | Switch on, the main loop, saving the won missions. |
| [Match.h](ArduwarsDX/Match.h) | Everything about the running match. This is also the save game. |
| [Turn.h](ArduwarsDX/Turn.h) | A player's turn, buying, fighting, capturing, starting and saving a match. |
| [Orders.h](ArduwarsDX/Orders.h) | Picking a target and the list of orders. |
| [Rules.h](ArduwarsDX/Rules.h) | Walking, damage, cover, seeing, loading units onto carriers. Prices, strength and range of each unit, and who can hit whom. |
| [AI.h](ArduwarsDX/AI.h) | The computer player. |
| [Leads.h](ArduwarsDX/Leads.h), [Charge.h](ArduwarsDX/Charge.h) | The characters, their ultimates, what they say in a battle (`talk`, the lines are in [talk.txt](Assets/Story/talk.txt), the pictures from [talk.py](tools/talk.py)), and the order SIGNAL that charges them. |
| [MapView.h](ArduwarsDX/MapView.h) | The camera, the cursor, loading a map, the glints on the sea. |
| [MapDraw.h](ArduwarsDX/MapDraw.h), [RowUnpack.h](ArduwarsDX/RowUnpack.h) | Drawing the map, unpacking its rows. |
| [Fog.h](ArduwarsDX/Fog.h) | The fog's bits. Who sees what is in Rules.h. |
| [Bar.h](ArduwarsDX/Bar.h) | The top bar. |
| [Battle.h](ArduwarsDX/Battle.h) | The fight scene. |
| [Story.h](ArduwarsDX/Story.h) | The story map and the talking scenes. |
| [Title.h](ArduwarsDX/Title.h) | Start screen, menus, options, map and character picker, result screen. |
| [Strips.h](ArduwarsDX/Strips.h), [Text.h](ArduwarsDX/Text.h) | Finished strips and bands, letters and boxes. |
| [Music.h](ArduwarsDX/Music.h), [instruments.h](ArduwarsDX/instruments.h) | Music with 4 voices, and the sound effects. |
| [Device.h](ArduwarsDX/Device.h) | The cache, unpacking pictures, simple drawing. |
| [CardFile.h](ArduwarsDX/CardFile.h) | Finds the game's files on the SD card, reads them and writes the save. |
| [Chip.h](ArduwarsDX/Chip.h) | Screen, buttons and clock of the CHGame. |
| [Rooms.h](ArduwarsDX/Rooms.h) | Brings the parts of the program that wait on the card. See the next section. |
| [Features.h](ArduwarsDX/Features.h) | Switches for unfinished features. |
| [SimTest.h](ArduwarsDX/SimTest.h) | Commands for tests, only in the simulator. |
| [card.h](ArduwarsDX/card.h) | Where everything lies in the card file. `dxcard.py` makes it. |
| [order.h](ArduwarsDX/order.h) | The order of the functions in program memory. [order.py](ArduwarsDX/tools/order.py) makes it. See trick 3. |

All `.h` files are pulled into `ArduwarsDX.ino`, so the compiler sees the game as one big file.

## Parts of the program that wait on the card

The whole program is too big for the CHGame's program memory. But its parts never run all at once: while you are in the
menu, nobody fights. So 12 parts lie on the SD card. One place in working memory, the room, holds the part that runs now.
When another one is needed, it takes that place. That takes about 1.5 ms.

| Part | What is in it |
|---|---|
| always | Two fast routines that every screen needs. They come once, at the start. |
| map | Drawing the rows of a map. |
| start, menu | The start screen and the pickers. The menu, the options and the results. |
| battle | The fight scene. |
| goal, score, shop, skill | The computer player: where a unit goes, the points of each tile, buying, the ultimate. |
| story | The talking scenes and the end credits. |
| turn, hack | The start of a turn. The hack game of mission 15 and which orders a unit has. |

[Rooms.h](ArduwarsDX/Rooms.h) has three words for it:

- `ROOM(part, name)` in front of a function puts it into a part. Only functions of the same part may call it.
- `DOOR(part, ...)` gives such a function a door for everybody else. The door brings the part, calls the function, then
  brings back the part that was there before.
- `InRoom<Room_part> in;` does the same for the rest of a block.

Build the program with `python3 tools/board.py`, not with `chgame build`. It puts the parts into the card file, behind the
game's data. It also looks at every call in the finished program and stops when one goes into a part that may not be
there. The program and the card file of one build belong together: with another card file the game shows a card with
a `!`. The simulator on your computer has room for all, there the parts do nothing.

## Where the data lives

The game has no classes of its own. It keeps its data in simple groups, called structs.

| Struct | What it holds | File |
|---|---|---|
| `AWKept` | All that is saved: the match, the characters, the options, the won missions. | Match.h |
| `AWMatch` | The whole match. There is one, called `match`. | Match.h |
| `AWUnit` | One unit: place, kind, health. Kinds 0 to 20, in this order: 0-4 foot-units, 5-12 vehicles, 13-16 aircraft, 17-20 ships. | Match.h |
| `AWBuilding` | One building: owner, how far it is captured. | Match.h |
| `AWLeads` | Who leads each side, and how far the ultimate is charged. | Match.h |
| `AWMapHeader` | The size of the map and where to find it on the card. | Device.h |
| `AWThing` | One thing to draw on the map. | MapDraw.h |
| `AWList`, `AWBattle`, `AWStory` | The menu, the fight scene, the story map. | Turn.h |

## How the data is packed

All pictures, maps, texts and music lie in one file on the SD card, `AWDATA.BIN`. The first version had 268 MB.
Now it has 36.6 MB, and every picture still has all its pixels.

[tools/dxcard.py](tools/dxcard.py) makes the file and packs it. [play.sh](play.sh) runs it again after a change in `Assets/` or `tools/`.

The CHGame has little memory, a picture has only 33 ms, and the card gives 512 bytes at a time (a block).
So everything is packed in small pieces, and the game can unpack each piece without the others.

| What | How it is packed | Packed by | Unpacked by |
|---|---|---|---|
| Full pictures: menus, story, credits, shop, battle backgrounds | Block by block | [pack.cpp](tools/pack.cpp) | `unpackBlock()` in [Device.h](ArduwarsDX/Device.h) |
| Battle maps and the overworld | Row by row | `packRow()` and `mapStrip()` in [dxcard.py](tools/dxcard.py) | [RowUnpack.h](ArduwarsDX/RowUnpack.h), called in [MapDraw.h](ArduwarsDX/MapDraw.h) |
| Clouds on battle maps | Behind the map's rows, laid over the map live | [mapfog.py](tools/mapfog.py) and `packRow()` | [rowclouds.S](tools/rowclouds.S), in the simulator `rowClouds()` in [MapDraw.h](ArduwarsDX/MapDraw.h) |

**Full pictures.** Each block is packed in the way of LZ4, a known packing method. It is a row of steps. A step says
"take the next bytes as they are" or "copy 3 to 66 bytes from further back in this block". Many blocks are the same:
of 257,349 only 89,637 are different. Where 3 or more blocks in a row were there before, they are not stored again.
A list says where each block begins. This makes 20 MB out of 132.

**Maps.** A map is cut into upright strips, 176 pixels wide, one every 48 pixels. The screen is 128 pixels wide, so
each view lies in one strip. Each row is packed in groups of 8 pixels:

| The 8 pixels | Room, after 1 bit that says if they are new |
|---|---|
| The same as the group to the left | nothing more |
| One color | 1 byte |
| Two colors | 2 bytes |
| More colors | 5 bytes |

On battle maps a row also says how far in front its trees, mountains and buildings stand. So a unit can walk behind them.
A list says where every 16th row begins. The game starts there and goes past the rows it does not need.

**Clouds.** The game lays them over the map anew in each picture, so the card needs them only once.
Painted into the maps, one copy for each step they drift, they took about 30 MB.
The few clouds of the overworld are still painted in.

**The unpackers.** The program that unpacks a map row and the one that draws the clouds lie on the card too, like other
parts of the program.

**Not packed.** Texts and music. Units and other small sprites are not packed either, they just lie there without their see-through edges.

## How we made it fit

The CHGame has 50,944 bytes for the program and 18,416 bytes of working memory (RAM), plus 2,048 for the calls between
functions. The game uses nearly all of the working memory and about 43,000 bytes for the program. Here are the biggest tricks.
A number shows how many bytes a trick saved when we measured it.

1. **Big things live on the SD card.** Pictures, maps, words, story and music are there. The program memory is
   for code and a few small tables, like the prices and the damage.
2. **Our own drivers.** [Chip.h](ArduwarsDX/Chip.h) talks to the screen and the buttons itself, in place of the
   CHGame library. Saves 2,800 bytes and 1,400 bytes of RAM.
3. **The functions sit in a clever order.** A call to a function less than 2 KB away takes 2 bytes of code.
   A farther call takes 4. [order.py](ArduwarsDX/tools/order.py) finds an order that keeps functions that call each
   other close, and writes it to [order.h](ArduwarsDX/order.h). Saves about 1,500 bytes.
4. **The two biggest blocks of memory come last.** Then all small variables lie so close together that one instruction
   reaches them. Saves 700 bytes.
5. **Strict compiler settings.** The compiler turns code into machine steps. 7 settings at the top of
   [ArduwarsDX.ino](ArduwarsDX/ArduwarsDX.ino) tell it to make the program small. The last 5 save about 550 bytes.
6. **Program parts on the card.** 12 parts of the program come from the card into RAM when they are needed. Saves about
   15,100 bytes. The program that draws the clouds (504 bytes) comes from there too, in each picture of the map.
7. **Your computer does the homework.** The card file holds each map as a finished picture, and the routes that the
   computer player follows. The CHGame only looks them up.
8. **One place for many jobs.** The menu, the fight and the story map never show together, so they use the same
   bytes. The rows on their way to the screen and the blocks from the card use the same buffer.
9. **Use every free byte as cache.** A block of 4,400 bytes holds the map in play, and right behind it the pictures at
   hand. A small map leaves more room for pictures.
