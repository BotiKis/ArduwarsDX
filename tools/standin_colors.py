# The colors of the game's screens. The map has its finished color art (below), some small gray pictures still get their colors by simple rules.
#
# 16 colors in 8 pairs: color 8 + n is the normal shade, color n the same shade in the fog. The game darkens by clearing
# one bit, so fog, a unit that is done and the move range cost nearly nothing. The dark 8 may also be used as normal colors.
import os
from PIL import Image
from graysprite import shade
# Number 2 is not a dark twin: the accents of player 1's units have it, in the light color of its character (leadSets in dxcard.py), Mira's pink without
# one. The unit sheets hold them in that pink. No map picture may use it. Fogged grass (10) is the dark pine (3): rowSpan in Device.h.
RGB4 = [0x112, 0x89A, 0xF8A, 0x243, 0x864, 0x257, 0x468, 0x712,    # fogged: black, stone, (the accents), dark pine, brown, deep water, army 1, army 2
        0x446, 0xFFF, 0x7A5, 0x485, 0xFD9, 0x5BC, 0xACE, 0xE33]    # road,   white, grass, pine, sand, water, army 1, army 2 (7, 15: the color of its character in a match)
RGB = [tuple((v >> s & 15) * 17 for s in (8, 4, 0)) for v in RGB4]
INDEX = {c: i for i, c in enumerate(RGB)}
# Each kind of screen has its own 16 colors (user, 2026-12-23), in the order of AWScene (Turn.h). They lie on the card, the game loads
# a set while the screen is black. STAND-IN: today all but the menus' are the map's colors. Change a row and draw that screen's pictures with it.
# In every set: 0 black, 1 light gray, 8 dark gray, 9 white (text and boxes; the menus: tan and olive for the grays). Black, the empty screen between two turns, shows the map's.
# In the story also 8 + n and n as pairs: the one who does not speak is drawn with bit 3 cleared.
# The menus and results have their own, taken from the color drawings of Mira and the tank (user, 2026-12-24):
#        black  tan    sky  olive  mount  hair d skin   hair  sky light white grass  grass d skin d uniform and light, tan dark
MenuRGB4 = [0x001, 0xCB8, 0x5BF, 0x452, 0x68A, 0xA35, 0xFDB, 0xE79, 0xBEF, 0xFFE, 0xAC5, 0x694, 0xD97, 0x223, 0x445, 0x875]   # 3, 10 and 11: the greens of the boxes, as on the map
TitleRGB4 = MenuRGB4[:12] + [0xFB3, 0x357] + MenuRGB4[14:]   # the start screen: the menus' with gold (jets, DX) for the dark skin and Aldren's navy for the near black
# The menu's picture tiles, and the map picker (the colors of the final map art). Their screens come finished from spikes/menu/bake.py
# The tiles: GIVE UP BATTLE? stands on them, so 3 and 11 are the boxes' greens here too, 10 (the line under its title) is tan.
TilesRGB4 = [0x001, 0xA35, 0x700, 0x452, 0xE21, 0x57A, 0xFDB, 0xE79, 0x334, 0xFFE, 0xCB8, 0x694, 0xD97, 0xF92, 0x4AE, 0xBCD]
PickerRGB4 = RGB4[:2] + [0x354] + RGB4[3:]   # with the dark grass
# The battle's: player 1 in steel blue, the enemy in gray and red, fire in color (user, 2026-12-24)
#          black  light  mid    steel d steel  red d  red    fire   dark   white  sand   brown  grass  green  green d sky
BattleRGB4 = [0x112, 0xCDE, 0x889, 0x357, 0x7AD, 0x712, 0xE33, 0xFB3, 0x445, 0xFFF, 0xFD9, 0xA74, 0x9C4, 0x5A3, 0x264, 0x7CF]
# The story's, shared by the portraits and the overworld (user, 2026-12-24)
StoryRGB4 = [0x112, 0x9AB, 0xACE, 0x243, 0xC87, 0x468, 0xA35, 0x643, 0x446, 0xFFF, 0x7A5, 0x485, 0xFCA, 0x5BC, 0xE79, 0xA86]
# The end credits', those of the end picture (user, 2026-12-24). 0 is the black the letters stand on, 9 the letters
EndRGB4 = [0x000, 0x112, 0x325, 0x427, 0x817, 0xC37, 0xF65, 0xF95, 0xFC6, 0xFFD, 0x659, 0x98C, 0xF8A, 0xC53, 0x622, 0xFA8]
Sets = {'Map': RGB4, 'Black': RGB4, 'Battle': BattleRGB4, 'Story': StoryRGB4, 'Menu': MenuRGB4, 'Title': TitleRGB4, 'Tiles': TilesRGB4, 'Picker': PickerRGB4, 'Roll': EndRGB4}   # story: 13 is the sea there too, the gray of today's picture
# In a battle 11 and 6 are the light colors of player 1's and player 2's characters (leadSets in dxcard.py), here those without a character. The pictures' own
# brown and red go to 2 and 5 (screens.battle), so 5 is a red for the fire too
OnCard = {**Sets, 'Battle': BattleRGB4[:5] + [0xB22] + BattleRGB4[6:11] + [0xACE] + BattleRGB4[12:]}
def rgb(v): return tuple((v >> s & 15) * 17 for s in (8, 4, 0))
Index = {k: {rgb(v): i for i, v in enumerate(s)} for k, s in Sets.items()}   # a pixel's color to its number in the set of its screen
def c565(v): r, g, b = rgb(v); return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
#              black dark light white
House, Paper = (0, 4, 12, 9), (0, 8, 1, 9)
Army = [(0, 6, 14, 9), (0, 7, 15, 9)]
Flag = [(0, 6, 14, 14), (0, 7, 15, 15)]

def paint(im, colors):   # gray picture to palette colors, pixels there or see-through
    im = im.convert('RGBA'); out = Image.new('RGBA', im.size); a, b = im.load(), out.load()
    for y in range(im.height):
        for x in range(im.width):
            if a[x, y][3] >= 128: b[x, y] = RGB[colors[shade(*a[x, y][:3])]] + (255,)
    return out

def paintIn(s, im, colors):   # the same in the colors of screen s
    own = {RGB[i]: rgb(v) for i, v in enumerate(Sets[s])}; out = paint(im, colors); px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            if px[x, y][3]: px[x, y] = own[px[x, y][:3]] + (255,)
    return out

# The finished color art of the map (user, 2026-12-24): Assets/GamespritesColor/map, laid out as the gray sheets, in the colors RGB4.
# Made in the workspace, sources/color-art (port.py).
ColorArt = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../Assets/GamespritesColor/map')
def art(name): return Image.open(os.path.join(ColorArt, name)).convert('RGBA')
def cells(im, w, h): return [im.crop((x, y, x + w, y + h)) for y in range(0, im.height, h) for x in range(0, im.width, w)]
def custom(name, im):   # a map's own picture (an upload of the Map Builder): as it is when it holds only the map's 16 colors, else (4 grays, from before) its color version by name, else in sand
    im = im.convert('RGBA'); im.putdata([p[:3] + (255,) if p[3] >= 128 else (0, 0, 0, 0) for p in im.getdata()])
    im.putdata([RGB[3] + (p[3],) if p[:3] == rgb(0x354) else p for p in im.getdata()])   # the dark grass, a color of the map until the accents took its place
    if all(INDEX.get(p[:3], 2) != 2 for p in im.getdata() if p[3]): return im
    path = f'custom/{name}.png'
    if os.path.exists(os.path.join(ColorArt, path)) and art(path).size == im.size: return art(path)
    print(f'no color picture for the sprite "{name}": drawn in sand'); return paint(im, House)

def test():
    im = Image.new('RGBA', (3, 1)); im.putdata([RGB[15] + (255,), RGB[13] + (255,), (9, 9, 9, 0)])
    assert list(custom('x', im).getdata()) == [RGB[15] + (255,), RGB[13] + (255,), (0, 0, 0, 0)]   # in the map's colors: kept
    im.putpixel((1, 0), (85, 85, 85, 255)); assert custom('x', im).getpixel((1, 0)) == RGB[House[1]] + (255,)   # a gray one: sand
