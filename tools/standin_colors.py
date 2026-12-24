# STAND-IN COLORS. Not final art: today's 4 gray pictures get colors by simple rules, so the armies,
# grass, forest, road, water and buildings can be told apart. The user draws the real color art.
#
# 16 colors in 8 pairs: color 8 + n is the normal shade, color n the same shade in the fog. The game darkens by clearing
# one bit, so fog, a unit that is done and the move range cost nearly nothing. The dark 8 may also be used as normal colors.
from PIL import Image
from mapconv import terrainKind, waterMask, TerrainTiles, RiverIds, FlatSlots, GroundSlots
from graysprite import shade
RGB4 = [0x001, 0x778, 0x562, 0x242, 0x864, 0x258, 0x821, 0x326,    # fogged: black, white, grass, leaves, sand, water, army 1, army 2
        0x667, 0xFFE, 0xAD5, 0x4A3, 0xEC8, 0x5BE, 0xF73, 0x96F]    # road,   white, grass, leaves, sand, water, army 1, army 2
RGB = [tuple((v >> s & 15) * 17 for s in (8, 4, 0)) for v in RGB4]
INDEX = {c: i for i, c in enumerate(RGB)}
# Each kind of screen has its own 16 colors (user, 2026-12-23), in the order of AWScene (Turn.h). They lie on the card, the game loads
# a set while the screen is black. STAND-IN: today all four are the map's colors. Change a row and draw that screen's pictures with it.
# In every set: 0 black, 1 light gray, 8 dark gray, 9 white (text and boxes). Black, the empty screen between two turns, shows the map's.
# In the story also 8 + n and n as pairs: the one who does not speak is drawn with bit 3 cleared.
Sets = {'Map': RGB4, 'Black': RGB4, 'Battle': RGB4, 'Story': RGB4, 'Menu': RGB4}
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
    for x, y in water: b[x, y] = RGB[13 if shade(*a[x, y][:3]) != 3 else 9] + (255,)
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
