# Arduwars DX Map Builder

Paint maps for Arduwars DX in the browser, in the colors of the game. It is not online, run it on your computer. The page at https://botikis.github.io/ArduwarsFX/ is the one for Arduwars FX.

The [guide](guide.html) explains painting, win conditions, limits, and how to build the game with your map. It is also in the Help menu.

## Run it on your computer

Start a web server in the main folder of the game, then open http://localhost:8000/MapBuilder/

```bash
python3 -m http.server 8000
```

The page loads nothing from other sites. Your maps are saved in your browser.

## Your map in the game

Put the `.tmx` into `Assets/MapData` and run `./play.sh`. The guide has all steps.

## More about the tools

- Scenery (barn, ruins, buoy) is placed anywhere, not on the tile grid. Click to place, drag to fine tune, the Move tool drags a piece, arrow keys nudge a pixel, Snap (or Shift) snaps to a tile, right-click removes.
- Grass, Tall grass, Trees and Stones are brushes: drag to scatter pieces, hold Option to take them away. Looks only.
- Dirt road: painted by tiles like the road, joins itself and the road. Looks only, no bridges.
- Cracked earth, Paving stones, Marsh and Ploughed soil (furrow direction in the inspector): painted by tiles ("Size" in the inspector paints a round patch), the edges fade by themselves. "Placement: Free" (or Shift) puts a patch right under the pointer, off the tiles. Looks only, on plains, grass, fields, forest, hills and mountains (there it shows only where the tile shows grass), and on flat roads when "Keep off roads" is unticked. Ploughed soil replaces the old field pieces, maps that have them still show them.
- Rocky ground: painted like cracked earth.
- Map settings: under "Playable in" tick VS AI, VS PLAYER or both (both off hides the map) and give the map a Category (its heading in the map lists, up to 17 letters, empty goes last under OTHER). Every map has a win condition. In VS AI and VS PLAYER it is Player 1's goal.
- Escort: set the win condition in the map settings, select one tile with Tile select and tick Goal tile. Any scenery can stand on it, the game shows only the picture.
- Custom Scenery: every map offers the game's own pictures (`LIBRARY` in `art.js`: `custom-*.png` in `Assets/GamespritesColor/map/custom/`), a picked one goes into the map file. Add your own picture with + (any size, see-through around it). A window sets its size, how it is shrunk, how its colors become the 16 colors of the map, and the dithering (`import.js`, check: `node tools/importtest.js`). It is kept inside the map file. A picture from before, in 4 grays, shows its color version of the same name and size in `Assets/GamespritesColor/map/custom/`, or black, brown, sand and white without one: upload it again to give it colors. Place it anywhere, also on the black around the map. Flat ground never covers it. Forests, hills, mountains, bridges, buildings and scenery in front of it do. "Paint on top" draws it over all ground, buildings and scenery, units stay above it. A file with the same name replaces the picture. Rename it in the inspector, delete it there or with the X on its button (its placed copies go too). Looks only.
- Clouds: the fog of the fog machine, 5 pictures of the game (`CLOUDS` in `art.js`, from `Assets/GamespritesColor/map/clouds/`). They hover above everything, units too, half see-through, can lie on each other and drift slowly in the game. Looks only. Mirror in the inspector turns one to the other tile direction. The Eraser has the tick Clouds, Tile select and Lasso have Select clouds too: both are on by themselves after a cloud was placed, else clouds are left alone (Tile select takes a cloud that lies over the middle of a selected tile, Lasso one whose picture middle is in the loop). The map file holds only their places (object layer `Clouds`). `fog.js` makes the dots, `tools/mapfog.py` the same ones for the game (check: `python3 tools/mapfog.py`).
- Hold position: select a Player 2 unit and tick "Hold position" in the inspector. The AI never moves it, it attacks what comes into its reach and guards its tile. A red HOLD tag shows it. Only in VS AI matches.
- Mountain range: a big mountain, 2 by 2 tiles, in Scenery. Place it anywhere on land, like a ruin. Looks only: the tiles under it keep their own rules, so paint mountains under it.

## Files

- `index.html` is the builder, `guide.html` the guide, `guide/` its pictures. No build step.
- `tiles.png`, `custom/`, `units.png`, `unitsEnemy.png` and `art.js` (the colors) come from the game's color art in `Assets/GamespritesColor/map/`. `./run.sh mapbuilder` in the main folder refreshes them (`tools/builderart.py`). Player 2 shows the old units in red until `unitsEnemy_24x24.png` is there.
- `fonts/` (Silkscreen, IBM Plex) and `vendor/` (JSZip) are third party, their licenses are next to them.
- `.github/workflows/pages.yml` in the main folder would put this folder online, with the maps of `Assets/MapData` as examples.
