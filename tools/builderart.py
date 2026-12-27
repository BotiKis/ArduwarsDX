# Copies the game's color art into the Map Builder, through the card tool's own functions, so both show the same.
# usage: python3 tools/builderart.py   (./run.sh mapbuilder, needs Pillow). Run it after the art changes.
# Writes into MapBuilder/: tiles.png (as it is), custom/ (the maps' own pictures in color, by sprite name),
# units.png and unitsEnemy.png (cells of 26x26: step 0 with the outline the game adds, a row per kind in the order of units.tsx (MapKinds),
# columns front-right, back-right, front-left, back-left) and art.js (the colors, which custom pictures there are, and the ones every map offers).
import base64, json, os, shutil
from PIL import Image, ImageOps
import dxcard
import standin_colors as color
OUT = os.path.join(dxcard.ROOT, 'MapBuilder')

def b64(name): return base64.b64encode(open(os.path.join(OUT, 'custom', name + '.png'), 'rb').read()).decode()

def main():
    shutil.copyfile(os.path.join(color.ColorArt, 'tiles.png'), os.path.join(OUT, 'tiles.png'))
    shutil.rmtree(os.path.join(OUT, 'custom'), ignore_errors=True)
    shutil.copytree(os.path.join(color.ColorArt, 'custom'), os.path.join(OUT, 'custom'), ignore=lambda d, names: [n for n in names if not n.endswith('.png')])
    for side, name in enumerate(('units.png', 'unitsEnemy.png')):
        sheet = Image.new('RGBA', (26 * 4, 26 * dxcard.Kinds))
        for kind in range(dxcard.Kinds):
            for i, step in enumerate((0, 8)):   # front-right, back-right: the left facings are their mirrors
                im = Image.new('RGBA', (26, 26))
                im.putdata([(0, 0, 0, 0) if v is None else color.RGB[v] + (255,) for r in dxcard.unitRows(side, dxcard.mapconv.MapKinds[kind], step) for v in r])
                sheet.paste(im, (i * 26, kind * 26)); sheet.paste(ImageOps.mirror(im), (i * 26 + 52, kind * 26))
        sheet.save(os.path.join(OUT, name))
    names = sorted(f[:-4] for f in os.listdir(os.path.join(OUT, 'custom')))
    clouds = {f[6:-4]: base64.b64encode(open(os.path.join(color.ColorArt, 'clouds', f), 'rb').read()).decode() for f in sorted(os.listdir(os.path.join(color.ColorArt, 'clouds'))) if f.endswith('.png')}
    with open(os.path.join(OUT, 'art.js'), 'w') as f:
        f.write('// Made by tools/builderart.py. Do not edit.\n'
                f'const BLACK = {json.dumps("#%02x%02x%02x" % color.RGB[0])};   // the empty space around the map\n'
                f'const PALETTE = {json.dumps(color.RGB[:2] + color.RGB[3:4] + color.RGB[3:])};   // the colors of the map by number, uploaded pictures take them. 2 is only for the accents of the units: it repeats 3\n'
                f'const SAND = {json.dumps([color.RGB[i] for i in color.House])};   // an older upload in 4 grays without a color version: its shades in the game, dark to light\n'
                f'const COLORED = {json.dumps(names)};   // pictures with a color version in custom/\n'
                f'const LIBRARY = {json.dumps({n: b64(n) for n in names if n.startswith("custom-")})};   // the game\'s own custom scenery, offered in every map: PNG in base64\n'
                f'const CLOUDS = {json.dumps(clouds)};   // the fog clouds that hover above everything (tools/mapfog.py)\n')
    print('Map Builder art copied: tiles.png, units.png, unitsEnemy.png, custom/, art.js')

if __name__ == '__main__': main()
