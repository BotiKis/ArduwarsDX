# Arduwars DX

<p align="center"><img src="Assets/ReadmeAssets/header.png" width="828" alt="Arduwars DX, tactical strategy operations. Commander Mira points the way from the hatch of a tank. Soldiers run on both sides, four fighter planes fly above."></p>

**Arduwars DX** is a turn-based strategy game for the CHGame. It brings [Arduwars FX](https://github.com/BotiKis/ArduwarsFX) to color and adds characters with ultimates, two new units, a smarter computer player and three difficulty levels.

Raise an army, hold the cities and take the enemy headquarters. Play the story, fight the computer, or share one CHGame with a friend.

> **Download:** [Arduwars DX 1.0.1](https://github.com/BotiKis/ArduwarsDX/releases/latest), released 2026-12-30. The file for the SD card is `ArduwarsDX-1.0.1-sdcard.zip`. How to install it: [Put it on your CHGame](#put-it-on-your-chgame).

<p align="center"><img src="Assets/ReadmeAssets/chapter-start.png" width="828" alt="Chapter: Start. Mira and Pip look worried."></p>

## Features

* A story with 16 missions
* 23 maps, against the computer or a friend
* 21 units and 8 characters
* A [Map Builder](MapBuilder/README.md) for your own maps

<p align="center"><img src="Assets/ReadmeAssets/report-1.png" width="828" alt="Report 01, the war, 40 years ago: A great war burns the continent. It ends with a treaty between four countries. It buys 40 years of peace."></p>

## Controls

| Button | On the map | In menus |
|---|---|---|
| **D-pad** | Move the map. The cursor stays in the middle. | Choose a line |
| **B** | Select a unit, move it, open a shop or the command box | Confirm |
| **A** | Hold it to move faster | Go back |

* **Changed your mind about a unit?** Press B on its own tile, then choose **Return**.
* **Attacking:** with an enemy in range, the sight is on it at once. The D-pad picks another target, B attacks, A opens the other orders.
* **Enemy unit:** press B on it to see the area it can hit in its next turn.
* **Undo turn:** press B on an empty tile and choose **Undo turn** to go back to the start of your turn. Always on Easy, once a battle on Normal, never on Hard or against a friend.
* **Enemy turn:** hold A to speed it up. After a moment, B skips the rest of it. Holding A also speeds up your own battles.
* **Picking a map or a character:** UP and DOWN turn the dial, B picks. For maps, LEFT and RIGHT slide to the next group.
* **Shop:** UP and DOWN choose a unit, LEFT and RIGHT slide to the next group, B buys.
* **Options:** UP and DOWN choose, LEFT and RIGHT change the value.
* **Story map:** the D-pad scrolls (faster with A held), B opens the mission box.
* **Story scenes:** B shows the next box, A skips the scene.

<p align="center"><img src="Assets/ReadmeAssets/chapter-play.png" width="828" alt="Chapter: How to play. Mira points the way from the hatch of a tank."></p>

## How a turn works

<p align="center"><img src="Assets/ReadmeAssets/move.gif" width="828" alt="A Tank is selected, an arrow shows the way and the Tank drives there."></p>

1. Select one of your units with B. The tiles it can reach light up.
2. Move the cursor. An arrow shows the way. Press B to move.
3. Give an order:
   * **Attack** when an enemy is in range.
   * **Capture** with a foot unit (Soldier, Mech, Specops, Bulwark or Mortar) on a building that is not yours.
   * **Fortify** when a land unit stayed where it was. It digs in for more defense, until the first hit.
   * **Signal** when a unit has not moved. It charges your [ultimate](#characters-and-ultimates).
   * **Load** and **Unload** to carry units. The Assist and the Airlift take 1 foot unit, the Lander takes 2 foot units or vehicles over water.
   * **Move** or **Skip turn** to end the unit's turn.
4. When you are done, press B on an empty tile and choose **End turn**.

<p align="center"><img src="Assets/ReadmeAssets/battle.gif" width="828" alt="The battle scene: Bigtanks fire at Rams in a city, one Ram blows up, the others hit back"></p>

* **Fights:** a hurt unit hits weaker. Cover from hills, forests, mountains and buildings helps a little, but not aircraft. If the attacker stands in cover too, only the difference counts. Close range units strike back.
* **Money:** every city you own pays you at the start of your turn. Spend it at your workshop, airport or shipyard.
* **Healing:** a unit on one of your buildings gets 1 health back each turn. Aircraft need an airport, ships a shipyard.
* **Walls:** only aircraft cross them. Heavy weapons and the Ram break a cracked wall.
* **Fog:** you only see what your units and buildings see. Walk into a hidden enemy and it is an ambush.

<p align="center"><img src="Assets/ReadmeAssets/report-2.png" width="828" alt="Report 02, the fog, 10 years ago: A gray fog rises in the far north. It never leaves. Boats that sail in come out fast. What hides there?"></p>

## Characters and ultimates

In VS AI and VS PLAYER each side has a character with an ultimate. You pick yours, the computer gets one by chance. One of the 8 is locked for both of you until you finish the story.

In the story, the third mission brings the first ultimate. From then on, you have the ultimate of the mission's main character. Later, the enemy has one too.

| Character | Ultimate | What it does |
|---|---|---|
| **Mira** | Never give up | This turn, your units attack as if at full health. |
| **Pip** | Spare parts | This turn, a unit that destroys an enemy gets 3 health back. |
| **Branka** | Fair fight | This turn, 2 more damage against units with 8 or more health. |
| **Vree** | Foreclosure | This turn, you capture twice as fast, but not a headquarters. |
| **Nil + Noll** | Funnel funds | You take half of the enemy's next income, 4000 at most. |
| **???** | ??? | Locked. Finish the story. |
| **Sable** | Gray fog | In the next turn, the enemy sees only 1 tile far. |
| **Tomas** | Patch up | All your units get 2 health back at once. |

* **Charge it:** give the order **Signal** to units that have not moved. It ends their turn. With an enemy in sight 4 tiles away or nearer, it counts double.
* **The price:** in its next turn, the enemy sees every unit that gave a signal. A bigger army needs more signals.
* **Use it:** when the bar under your money is full, press B on an empty tile and choose **Ultimate**.

<p align="center"><img src="Assets/ReadmeAssets/report-3.png" width="828" alt="Report 03, Kavosk, last winter: Chancellor Vree orders new tanks. Kavosk asks why. Her answer: the numbers are very clear."></p>

## How to win

Take the enemy headquarters, or destroy every enemy unit. Story missions and your own maps can add a goal for player 1: hold out for some days, capture one building, or bring someone safely to a place.

Everything else is in the [instruction manual](Manual/ArduwarsDX-Manual.pdf) (PDF, 40 pages).

<p align="center"><img src="Assets/ReadmeAssets/chapter-modes.png" width="828" alt="Chapter: Game modes. Mira and Vree shout at each other."></p>

## Options

* **Difficulty:** Easy, Normal or Hard, for the story and VS AI. It starts at Normal.
* **Sound:** separate levels for the volume, the music, the effects and the menus.
* **Delete save:** removes your saved match and your story progress.
* **Credits:** who made the game.
* **At night:** something barks in here. Pip took notes, see the manual.

<p align="center"><img src="Assets/ReadmeAssets/chapter-units.png" width="828" alt="Chapter: Units. A Heli, a Bomber, a Bigtank and a Soldier."></p>

## Units

You see each unit twice: yours on the left in light blue, the enemy's on the right in dark gray.

### On foot

<p align="center"><img src="Assets/ReadmeAssets/units/foot.gif" width="828" alt="Five units side by side: Soldier, Mech, Specops, Bulwark, Mortar. Each one twice, yours on the left, the enemy's on the right."></p>

* **Soldier:** cheap. Takes buildings.
* **Mech:** slow, but made to break Tanks and Bulwarks.
* **Specops:** the elite on foot. Fast and deadly.
* **Bulwark:** a foot unit with a lot of armor. Takes buildings.
* **Mortar:** New in DX. Weak hits on land units and ships, but from up to 4 tiles away. Takes buildings.

### Vehicles

<p align="center"><img src="Assets/ReadmeAssets/units/vehicles-1.gif" width="828" alt="Four units side by side: Scout, Ram, Assist, Tank. Each one twice, yours on the left, the enemy's on the right."></p>

<p align="center"><img src="Assets/ReadmeAssets/units/vehicles-2.gif" width="828" alt="Four units side by side: Bigtank, Artillery, Rocket, Missiles. Each one twice, yours on the left, the enemy's on the right."></p>

* **Scout:** a very quick car that sees far.
* **Ram:** New in DX. Armor and cover do not help against it.
* **Assist:** carries 1 foot unit and heals its neighbors.
* **Tank:** the backbone of a land army.
* **Bigtank:** heavy armor and a very big gun.
* **Artillery:** shells land units and ships from afar.
* **Rocket:** long range against everything: land, air and sea.
* **Missiles:** hits everything the Rocket hits, most of it harder.

<p align="center"><img src="Assets/ReadmeAssets/report-4.png" width="828" alt="Report 04, Varenza, last spring. Nil: We are neutral. Noll: And busy. Our shipyards work day and night. Every buyer is a friend of ours."></p>

### Aircraft

<p align="center"><img src="Assets/ReadmeAssets/units/aircraft.gif" width="828" alt="Four units side by side: Airlift, Heli, Fighter, Bomber. Each one twice, yours on the left, the enemy's on the right."></p>

* **Airlift:** flies 1 foot unit anywhere. No weapons.
* **Heli:** flies and can hit everything.
* **Fighter:** rules the sky. Only fights aircraft.
* **Bomber:** the hardest blow from above.

<p align="center"><img src="Assets/ReadmeAssets/report-5.png" width="828" alt="Report 05, Aldren, last week: Commander Mira counts her army: a few tanks, some good sailors and one loud radio operator. That will do."></p>

### Ships

<p align="center"><img src="Assets/ReadmeAssets/units/ships.gif" width="828" alt="Four units side by side: Gunboat, Lander, Cruiser, Battleship. Each one twice, yours on the left, the enemy's on the right."></p>

* **Gunboat:** a small boat. Hits land units and ships.
* **Lander:** carries 2 foot units or vehicles over water. No weapons.
* **Cruiser:** strong against ships and Helis. Can not hit Fighters and Bombers.
* **Battleship:** huge guns that reach far.

Artillery, Rocket, Missiles and Battleship can not move and attack in the same turn. The Mortar can.

<p align="center"><img src="Assets/ReadmeAssets/chapter-extras.png" width="828" alt="Chapter: Extras. Pip holds his headphones and listens."></p>

## Put it on your CHGame

You need a CHGame Rev1 or Rev1.5, a microSD card up to 32 GB (FAT32) and a card reader. The game does not run on Rev0.

1. Download `ArduwarsDX-1.0.1-sdcard.zip` and unzip it.
2. Copy `ARDUWARS.CHG` into the folder `GAMES` on the card. Is there no such folder? Make one. Is there one? Do not replace it, your other games are in it.
3. Copy `AWDATA.BIN` and `AWSAVE.BIN` onto the card itself, not into a folder.
4. Put the card into the CHGame, choose ARDUWARS DX in the menu and press A. Leave the card in while you play.

**Update to a newer version:** always copy both `ARDUWARS.CHG` and `AWDATA.BIN`, they belong together. Never copy `AWSAVE.BIN`: the one on your card holds your saved battle, your story progress and your options.

**Only a white sign with an `!`?** The game can not use the files on the card. Copy `ARDUWARS.CHG` and `AWDATA.BIN` again, both from the same download, and look if `AWSAVE.BIN` is on the card. Copy that one only if it is missing.

There is also `ArduwarsDX-1.0.1.chgame` for the [CHGame website](https://play.chgame.website). Use it only for the first install: it can replace your save with an empty one. A card reader is much faster.

## Add your own maps

Make a map in the [Map Builder](MapBuilder/README.md) and download the `.tmx` file. Copy it into `Assets/MapData` and start the game with `./play.sh`. Your map shows in the VS AI or VS PLAYER list.

## Build it yourself

* `./play.sh` builds the game and opens it in a window on your computer, in the CHGame simulator. It needs the [CHGame repository](https://github.com/bateske/CHGame) with its tools set up in a folder `CHGame` next to this one, Python 3.10 or newer with Pillow, and SDL2.
* In that window, the arrow keys are the D-pad, X is B and Z is A.
* [Map Builder](MapBuilder/README.md)

To build it for the CHGame itself, you need a Mac, the same `CHGame` folder, `arduino-cli` and the CHGame board package 0.4.1. Run these in this order, because a part of the program goes into the card file:

```sh
python3 tools/dxcard.py
python3 tools/board.py
../CHGame/.venv/bin/chgame --sketch ArduwarsDX --board rev1 export --no-build
```

The result is `ArduwarsDX/build/ArduwarsDX.chgame`.

<p align="center"><img src="Assets/ReadmeAssets/report-6.png" width="828" alt="Report 06, Aldren, last night. Pip, radio log: The treaty ends at midnight. All quiet. Wait. Engines? In our valley? Commander! Wake up!"></p>

## Credits

* **Boti Kis**: director, designer, lead developer, pixel art and animation
* **Pharap** and **bitb4nger**: code of the first Arduwars, which this game grew from
* Big thanks to the **Arduboy community**, **Bateske** and the **Arduboy team**, the **CHGame team** and **Advance Wars By Web**
* **Bateske**: the CHGame, its library and its tools

### From the FX days

Arduwars DX is the port of Arduwars FX. These made the FX game possible:

* **Peter Brown (tiberiusbrown)**: the ArduboyG grayscale library, SpritesU and the Ardens emulator
* **MrBlinky**: the Arduboy FX libraries and tools

### Mapmakers

These maps are rebuilt from [Advance Wars By Web](https://awbw.amarriner.com/) with their creators' permission.

| In the game | Original map | Creator |
|---|---|---|
| AIR BLOCK | [Airplane Blockades](https://awbw.amarriner.com/prevmaps.php?maps_id=50278) | tst5383 |
| ALEA EST | [Alea Iacta Est](https://awbw.amarriner.com/prevmaps.php?maps_id=61764) | Bamboozle |
| CAUSTIC | [Caustic Finale](https://awbw.amarriner.com/prevmaps.php?maps_id=36927) | Hellraider |
| CONTACT | [Contact](https://awbw.amarriner.com/prevmaps.php?maps_id=37675) | SmackCakes2 |
| MIND TRAP | [Mind Trap](https://awbw.amarriner.com/prevmaps.php?maps_id=10419) | SmackCakes |
| NATURE | [Force of Nature](https://awbw.amarriner.com/prevmaps.php?maps_id=58876) | mori8 |
| NORMANDIE | [1vs1 Normandie](https://awbw.amarriner.com/prevmaps.php?maps_id=67073) | wyj_0081 |

### How it was made

Arduwars began in 2018 as a hand-written game by Boti Kis, with code by Pharap. bitb4nger joined in 2026. Boti designed the game, its rules and its look, and decides what goes in.

* **Code:** Boti Kis, Pharap and bitb4nger, since 2026 with help from Claude.
* **Art:** pixel art and animation by Boti Kis, with help from Nano Banana, Sprite Fusion and Retro Diffusion.
* **Music:** composed with Claude.
* **Texts:** Boti Kis, polished with Claude.

### Third-party credits

* **ArduboyG** and **SpritesU** by Peter Brown, MIT license. They belong to the FX code in `ArduwarsFX/` and are not in the DX program. The license text is in `ArduwarsFX/ArduboyG-LICENSE.txt`.
* **Arduboy2** (Chris J. Martinez, Kevin Bates, Josh Goebel, Scott Allen, Ross O. Shoger) and **ArduboyFX** (MrBlinky) come with MrBlinky's Arduboy board package. Only the FX code uses them. They are not part of this repository.
* `tools/fxdata-build.py` is MrBlinky's Arduboy-Python-Utilities, version 1.15, CC0.
* The muzzle flash and impact effects of the battle scene are ported from the open pixel art effects library of [Sprite Fusion](https://www.spritefusion.com/) (MIT, by Hugo Duprez).
* The donate button shows the PayPal logo.
* **CHGame** by Kevin Bates (bateske), the libraries MIT or Apache 2.0. Its board package builds on the Arduino core for the CH32 by jobitjoseph and WCH.
* The Map Builder uses **JSZip** and the fonts **IBM Plex** and **Silkscreen**. Their license texts are next to them in `MapBuilder/`.

## License

The code is under the [BSD 3-Clause License](LICENSE). The maps in the Mapmakers table are rebuilt from other creators' maps. The license does not cover them: ask their creators.

The Arduwars art is for Arduwars maps and fan projects. Do not offer it as an asset pack of its own. Do not use it to train AI models.

## Do you like Arduwars DX?

Arduwars DX is free and should never be monetized.
Anyhow I would appreciate any little donation if you think this game was worth playing.

[![Donate with PayPal](Assets/ReadmeAssets/donate.gif)](https://paypal.me/BotiKis)

## Gameplay & Screenshots

<p align="center"><img src="Assets/ReadmeAssets/title.gif" width="828" alt="The moving start screen of Arduwars DX"></p>

<p align="center"><img src="Assets/ReadmeAssets/screens.png" width="828" alt="Twelve game screens: the start screen, the main menu, the map list, the character picker, a story scene, the story map, a match, the orders of a unit, the workshop, the battle scene, an ultimate, the options"></p>
