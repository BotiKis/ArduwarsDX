# Stand-in pictures for the start screen, the menus and the battle scene, made from the FX game's gray art. tools/dxcard.py puts them on the card.
import glob, os, re
from PIL import Image
import battleart
G = lambda ART, f: Image.open(os.path.join(ART, f)).convert('RGBA')
Lean, LeanY = (-6, -3, 3, 4, 10, 16, 24, 0), (-2, -1, 2, 1, 3, 5, 7, 0)   # the start screen's layers trails, mountains, ground, smoke, soldiers, tank, grass, logo: pixels at full lean
S = lambda f: Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin', f + '.png')).convert('RGBA')   # stand-ins, already in their screen's colors
def titles(): return [S(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/title-*.png')))]   # 8 layers, 144 high, the screen is their middle, then the drifting dust
def big(im, n=2): return im.resize((int(im.width * n), int(im.height * n)), Image.NEAREST)

def sprites(cells, color, ART, head):
    # the battle scene: stand-ins in tools/standin/, already in the battle's colors, made by spikes/battle/make.py of the workspace.
    # the figures: army, kind, 4 idle steps, facing right (the game mirrors them). The ships: army, kind, 4 steps, large. The plates: army, health 0-10, 0-7 shields
    def painted(*a): keep = color.paint; color.paint = lambda im, c, water=(): im; cells(*a); color.paint = keep   # cells() paints: these are painted
    def sheet(name, f, w, h): im = S('battle-' + f); painted(name, im, [(x, y, x + w, y + h) for y in range(0, im.height, h) for x in range(0, im.width, w)], 'Battle')
    sheet('Fighter', 'units', 48, 48); sheet('Ship', 'ships', 64, 96); sheet('Effect', 'fx', 32, 32); sheet('Boom', 'boom', 48, 48); sheet('Plate', 'plates', 64, 25)
    heads = color.paintIn('Menu', G(ART, 'menus/headings_80x16.png'), (0, 3, 1, 9)); painted('Head', heads, [(0, y, 80, y + 16) for y in range(48, 96, 16)], 'Menu')   # VICTORY, DEFEAT, DRAW
    _, y0, _, y1 = titles()[8].getbbox()   # the dust in front drifts: the game draws it over the picture
    head.append(f'constexpr uint8_t DustY = {y0}, DustH = {y1 - y0};   // the drifting layer: first row, height')

def screen(im):   # an index picture, 2 pixels a byte
    p = im.tobytes(); return bytes(a | b << 4 for a, b in zip(p[::2], p[1::2]))
def strips(at, const, color, ART):
    index = lambda im, s='Title': Image.frombytes('L', im.size, bytes(color.Index[s][p[:3]] if p[3] >= 128 else 0 for p in im.getdata()))
    out = bytearray()
    def add(name, data): const(name, at + len(out) // 512); out.extend(data + bytes(-len(data) % 512))
    # Mira slides in: a whole screen per step, the last one first. For VICTORY and DRAW, then DEFEAT. Stand-ins in tools/standin/, already in the menus' colors
    steps = [88]
    while steps[-1]: steps.append(steps[-1] * 3 // 4)
    menus = bytearray()
    for back, who, x, y in (('land', 'mira-salute', 4, -8), ('land-dusk', 'mira-sad', 4, -8)):
        for s in reversed(steps): im = S(back); pin = S(who); im.paste(pin, (x - s, y), pin); menus += screen(index(im, 'Menu'))
    add('MenuStrip', menus); const('MenuSlides', len(steps))
    for name, f, s in (('TilesStrip', 'tiles', 'Tiles'), ('PickerStrip', 'picker', 'Picker')): im = S(f); add(name, screen(Image.frombytes('L', im.size, bytes(color.Index[s][p[:3]] for p in im.getdata()))))   # finished screens of 16 blocks
    backs = S('battle-backs')
    def ground(i): b = backs.crop((i * 64, 0, i * 64 + 64, 107)); out = b.crop((0, 0, 64, 1)).resize((64, 128)); out.paste(b, (0, 21)); return out   # its top row goes on behind the plate
    add('BacksStrip', b''.join(screen(index(ground(i), 'Battle')) for i in range(14)) + b''.join(screen(index(ground(i).transpose(0), 'Battle')) for i in range(14)))   # then mirrored, for the right half
    over = titles()[:8]; pressed = S('note').crop((0, 19, 60, 38)); over[7] = over[7].convert('RGBA'); over[7].paste(pressed, (34 + 16, 108 + 8), pressed)   # PRESS and the pressed button stand still like the logo
    L = [(index(im), im.getchannel('A')) for im in over]
    every = bytearray()
    for y in range(11):
        for x in range(33):
            im = Image.new('L', (128, 128))
            for i, (l, a) in enumerate(L): im.paste(l, (64 - l.width // 2 + ((x * 4 - 64) * Lean[i] >> 6), -8 + ((y * 12 - 60) * LeanY[i] >> 6)), a)
            every += screen(im)
    add('TitleStrip', every)
    # The specks of dust behind the soldiers and the tank: the FX game's layer, 36 rows lower, there it is as high on Mira. The game draws them one by one.
    # 6 blocks per place of the glide: the specks' x and y, then for 27 of the 160 steps of their drift a bit each: is it on the screen and nothing in front?
    fx = G(ART, 'menus/title-04-backdust-160x64.png'); specks = bytearray()
    dots = [(x, y + 36) for y in range(64) for x in range(160) if fx.getpixel((x, y))[3]]; room = (len(dots) + 7) // 8; assert len(dots) * 2 + 27 * room <= 512
    for y in range(11):
        for x in range(33):
            lean = lambda dx, dy: ((x * 4 - 64) * dx >> 6, (y * 12 - 60) * dy >> 6)
            front = Image.new('L', (160, 128)); sx, sy = lean(7, 2)
            for i in (4, 5, 6, 7): dx, dy = lean(Lean[i], LeanY[i]); front.paste(255, (64 - L[i][0].width // 2 + dx, -8 + dy), L[i][1].point(lambda v: 255 * (v >= 128)))
            here = [((a - 16 + sx) % 160, b + sy) for a, b in dots]
            free = [sum((q < 128 and not front.getpixel((q, b))) << i for i, (a, b) in enumerate(here) for q in [(a - t) % 160]).to_bytes(room, 'little') for t in range(160)]
            for t in range(0, 160, 27): specks += (bytes(v for d in here for v in d) + b''.join(free[t:t + 27])).ljust(512, b'\0')
    add('SpeckStrip', specks); const('SpeckCount', len(dots)); const('SpeckTop', min(b for _, b in dots) - 2)
    # What the game keeps in memory for the start screen: the dust in front, 160 columns, 2 bits a pixel. The first row of the grass in each of its
    # columns, it hides the dust. The clouds, 256 columns that repeat, as runs: x, y, columns * 2 + (white or light sky)
    d = titles()[8]; _, y0, _, y1 = d.getbbox(); d = index(d.crop((0, y0, 160, y1)), 'Title'); keep = bytearray()
    a = titles()[8].crop((0, y0, 160, y1)); two = [0 if a.getpixel((x, y))[3] < 128 else {9: 1, 1: 2, 15: 3}[d.getpixel((x, y))] for y in range(y1 - y0) for x in range(160)]
    for i in range(0, len(two), 4): keep.append(sum(v << 2 * j for j, v in enumerate(two[i:i + 4])))
    g = L[6][1]; const('GrassAt', len(keep)); const('GrassWide', g.width); keep += bytes(next((y for y in range(144) if g.getpixel((x, y)) > 127), 144) for x in range(g.width))
    c = S('clouds'); q = index(c); runs = bytearray(); const('CloudsAt', len(keep))
    for y in range(c.height):
        x = 0
        while x < 256:
            n = 1; same = lambda x: (c.getpixel((x, y))[3] > 127, q.getpixel((x, y)))
            while x + n < 256 and n < 127 and same(x + n) == same(x): n += 1
            if same(x)[0]: runs += bytes([x, y, n * 2 + (q.getpixel((x, y)) == 9)])
            x += n
    keep += runs; const('CloudRuns', len(runs) // 3)
    # The first row of PRESS B in each column of the screen, it hides the dust too. Then the raised button, 20x19, 4 bits a pixel, 2 (sky) is see-through
    const('NoteTops', len(keep)); keep += bytes(next((y for y in range(108, 127) if 34 <= x < 94 and pressed.getpixel((x - 34, y - 108))[3] > 127), 255) for x in range(128))
    n = S('note'); q = index(n); v = lambda x, y: q.getpixel((x, y)) if n.getpixel((x, y))[3] > 127 else 2
    const('NoteAt', len(keep)); keep += bytes(v(x, y) | v(x + 1, y) << 4 for y in range(19) for x in range(40, 60, 2))
    const('TitleKeep', (len(keep) + 511) // 512); add('TitleData', keep)
    return bytes(out)
