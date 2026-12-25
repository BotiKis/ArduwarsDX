# STAND-IN COLORS. Not final art: today's 4 gray pictures get colors by simple rules, so the armies,
# grass, forest, road, water and buildings can be told apart. The user draws the real color art.
#
# 16 colors in 8 pairs: color 8 + n is the normal shade, color n the same shade in the fog. The game darkens by clearing
# one bit, so fog, a unit that is done and the move range cost nearly nothing. The dark 8 may also be used as normal colors.
from PIL import Image
from mapconv import terrainKind, waterMask, TerrainTiles, RiverIds, FlatSlots, GroundSlots
from graysprite import shade
RGB4 = [0x112, 0x778, 0x562, 0x242, 0x864, 0x258, 0x468, 0x712,    # fogged: black, white, grass, leaves, sand, water, army 1, army 2
        0x667, 0xFFE, 0xAD5, 0x4A3, 0xEC8, 0x5BE, 0xACE, 0xE33]    # road,   white, grass, leaves, sand, water, army 1, army 2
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
PickerRGB4 = [0x112, 0x89A, 0x354, 0x243, 0x864, 0x257, 0x468, 0x712, 0x446, 0xFFF, 0x7A5, 0x485, 0xFD9, 0x5BC, 0xACE, 0xE33]
# The battle's: player 1 in steel blue, the enemy in gray and red, fire in color (user, 2026-12-24)
#          black  light  mid    steel d steel  red d  red    fire   dark   white  sand   brown  grass  green  green d sky
BattleRGB4 = [0x112, 0xCDE, 0x889, 0x357, 0x7AD, 0x712, 0xE33, 0xFB3, 0x445, 0xFFF, 0xFD9, 0xA74, 0x9C4, 0x5A3, 0x264, 0x7CF]
# The story's, shared by the portraits and the overworld (user, 2026-12-24)
StoryRGB4 = [0x112, 0x9AB, 0xACE, 0x243, 0xC87, 0x468, 0xA35, 0x643, 0x446, 0xFFF, 0x7A5, 0x485, 0xFCA, 0x5BC, 0xE79, 0xA86]
# The end credits', those of the end picture (user, 2026-12-24). 0 is the black the letters stand on, 9 the letters
EndRGB4 = [0x000, 0x112, 0x325, 0x427, 0x817, 0xC37, 0xF65, 0xF95, 0xFC6, 0xFFD, 0x659, 0x98C, 0xF8A, 0xC53, 0x622, 0xFA8]
Sets = {'Map': RGB4, 'Black': RGB4, 'Battle': BattleRGB4, 'Story': StoryRGB4, 'Menu': MenuRGB4, 'Title': TitleRGB4, 'Tiles': TilesRGB4, 'Picker': PickerRGB4, 'Roll': EndRGB4}   # story: 13 is the sea there too, the gray of today's picture
# What the card gets: the map, and black between two turns, show the 16 colors of the final map art (user, 2026-12-24; MAP in the workspace's
# sources/color-art/colorart.py). The numbers mean the same in both, so the stand-in pictures are still painted and read with RGB4.
OnCard = {**Sets, 'Map': PickerRGB4, 'Black': PickerRGB4}
def rgb(v): return tuple((v >> s & 15) * 17 for s in (8, 4, 0))
Index = {k: {rgb(v): i for i, v in enumerate(s)} for k, s in Sets.items()}   # a pixel's color to its number in the set of its screen
def c565(v): r, g, b = rgb(v); return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
#              black dark light white
Grass, Rock, Hill = (0, 3, 11, 10), (0, 4, 12, 9), (0, 4, 12, 10)
Road, Shore, House = (0, 8, 11, 10), (0, 4, 12, 10), (0, 4, 12, 9)
Deck, Field, Paper = (0, 8, 12, 9), (0, 4, 12, 10), (0, 8, 1, 9)
Army = [(0, 6, 14, 9), (0, 7, 15, 9)]
Flag = [(0, 6, 14, 14), (0, 7, 15, 15)]

def paint(im, colors, water=()):   # gray picture to palette colors, pixels there or see-through
    im = im.convert('RGBA'); out = Image.new('RGBA', im.size); a, b = im.load(), out.load()
    for y in range(im.height):
        for x in range(im.width):
            if a[x, y][3] >= 128: b[x, y] = RGB[colors[shade(*a[x, y][:3])]] + (255,)
    for x, y in water: b[x, y] = RGB[13] + (255,)   # the sea is all 13: the game lights its glints there (glints in MapView.h)
    return out

def paintIn(s, im, colors):   # the same in the colors of screen s
    own = {RGB[i]: rgb(v) for i, v in enumerate(Sets[s])}; out = paint(im, colors); px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            if px[x, y][3]: px[x, y] = own[px[x, y][:3]] + (255,)
    return out

def whiteLines(im, out):   # small white spots on a road are its lines, big ones are the grass beside it
    a, b, seen = im.convert('RGBA').load(), out.load(), set()
    for y in range(im.height):
        for x in range(im.width):
            if (x, y) in seen or a[x, y] != (255,) * 4: continue
            spot, todo = [], [(x, y)]; seen.add((x, y))
            while todo:
                p = todo.pop(); spot.append(p)
                for q in ((p[0] + 1, p[1]), (p[0] - 1, p[1]), (p[0], p[1] + 1), (p[0], p[1] - 1)):
                    if 0 <= q[0] < im.width and 0 <= q[1] < im.height and q not in seen and a[q] == (255,) * 4: seen.add(q); todo.append(q)
            if len(spot) < 30:
                for p in spot: b[p] = RGB[9] + (255,)
    return out

def terrain(gray, wet):   # wet: the same tiles after mapconv.water()
    out = []
    for i, t in enumerate(wet):
        kind = terrainKind(i)
        water = waterMask(gray[i], gray[0]) if i < 15 or i in RiverIds else ()
        c = paint(t, {0: Grass, 1: Grass, 2: Rock, 3: Shore, 4: Shore, 5: Road, 6: Hill}[kind], water)
        out.append(whiteLines(t, c) if kind == 5 else c)
    return out

def scenery(pics):
    return {k: paint(im, Field if k in FlatSlots or k in GroundSlots else House if 54 <= k <= 58 else Grass) for k, im in pics.items()}
