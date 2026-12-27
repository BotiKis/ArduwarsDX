# Stand-in pictures for the start screen, the menus and the battle scene, made from the FX game's gray art. tools/dxcard.py puts them on the card.
import glob, os, re
from PIL import Image
import battleart, boxfont, prompts
G = lambda ART, f: Image.open(os.path.join(ART, f)).convert('RGBA')
Lean, LeanY = (-6, -3, 3, 4, 10, 16, 24, 0), (-2, -1, 2, 1, 3, 5, 7, 0)   # the start screen's layers trails, mountains, ground, smoke, soldiers, tank, grass, logo: pixels at full lean
S = lambda f: Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin', f + '.png')).convert('RGBA')   # stand-ins, already in their screen's colors
def titles(): return [S(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/title-*.png')))]   # 8 layers, 144 high, the screen is their middle, then the drifting dust
def big(im, n=2): return im.resize((int(im.width * n), int(im.height * n)), Image.NEAREST)

def battle(f, color, keep=()):   # a battle sheet without the colors 6 and 11: those are the characters'. keep: boxes that stay, 6 there is player 2's
    im = S('battle-' + f).convert('RGBA'); was = im.copy(); px = im.load(); to = {color.rgb(color.Sets['Battle'][a]): color.rgb(color.Sets['Battle'][b]) for a, b in ((6, 5), (11, 2))}
    for y in range(im.height):
        for x in range(im.width):
            if px[x, y][:3] in to: px[x, y] = to[px[x, y][:3]] + px[x, y][3:]
    for b in keep: im.paste(was.crop(b), b)
    return im
Digits = '010110010010111 111001111100111 111001111001111 101101111001001 111100111001111 111100111101111 111001001010010'.split()   # the shield's small numbers 1-7
def plate(right, name, health, shields, own):   # the battle's top bar, a white strip with a slanted edge in the side's color, the shield hangs over it (look picked by the user, 2026-12-27). {(x, y): color}
    p = {}
    def write(x, t):
        for c in t:
            g = boxfont.Data[ord(c) * 16:ord(c) * 16 + 16]; p.update({(x + i, 2 + j): 0 for j in range(11) for i in range(8) if g[1 + j] >> i & 1}); x += g[0]
    for y in range(21):
        for x in range(64):
            d = x - 8 + y // 2 if right else 62 - y // 2 - x   # from the edge's black line
            if d >= 0: p[x, y] = 0 if y == 20 or d == 0 else own if d <= 5 else 9
    for x in range(24 + right * 10, 38 + right * 10): p[x, 0] = own
    number = boxfont.bold(str(health)); write(14 if right else 3, name); write((61 if right else 51) + 1 - boxfont.width(number), number)
    bar = {(BarX[right] + i * 4 + k + (y < 16), y): own if i < health else 1 for i in range(10) for y in range(14, 18) for k in range(3)}   # Battle.h draws the lost ones
    p.update({(x + u, y + v): 0 for x, y in bar for u in (-1, 0, 1) for v in (-1, 0, 1)}); p.update(bar)
    if not shields: return p
    x0 = 1 if right else 49; shape = {(x, y) for y in range(12) for x in range(11) if min(x, 10 - x) >= max(0, y - 8) + (y == 11)}
    inside = lambda s: {(x, y) for x, y in s if {(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)} <= s}
    for y in range(13, 22):   # nothing of the edge beside the shield
        for x in range(0 if right else 44, x0 + 1):
            if right: p.pop((x, y), None)
            elif p.get((x, y)) == own: p[x, y] = 9
    p.update({(x0 + x + 1, 13 + y): 0 for x, y in shape})   # its shadow
    for part, c in (shape, 0), (inside(shape), 1), (inside(inside(shape)), own): p.update({(x0 + x, 12 + y): c for x, y in part})
    p.update({(x0 + 4 + i % 3, 15 + i // 3): 0 for i, on in enumerate(Digits[shields - 1]) if on == '1'})
    return p
BarX = 2, 19   # the first step of the health, left and right half, as in Battle.h
def sprites(cells, color, ART, head, text):
    # the battle scene: stand-ins in tools/standin/, already in the battle's colors, made by spikes/battle/make.py of the workspace.
    # the figures: army, kind, 4 idle steps, facing right (the game mirrors them). The ships: army, kind, 4 steps, large. The plates: left and right half,
    # PLAYER 1, PLAYER 2, YOU and ENEMY, health 0-10, 0-7 shields (Battle.h)
    def painted(*a): keep = color.paint; color.paint = lambda im, c, water=(): im; cells(*a); color.paint = keep   # cells() paints: these are painted
    def units():   # the sheet has its rows in the order of the map sheets, the game counts its kinds
        from dxcard import SheetOrder as order
        im = S('battle-units'); n = len(order); out = Image.new('RGBA', im.size)
        for i in range(2 * n): out.paste(im.crop((0, i * 48, im.width, i * 48 + 48)), (0, (i // n * n + order[i % n]) * 48))
        return out
    def sheet(name, f, w, h): im = units() if f == 'units' else S('battle-ships') if f == 'ships' else battle(f, color); painted(name, im, [(x, y, x + w, y + h) for y in range(0, im.height, h) for x in range(0, im.width, w)], 'Battle')
    sheet('Fighter', 'units', 48, 48); sheet('Ship', 'ships', 64, 96); sheet('Effect', 'fx', 32, 32); sheet('Boom', 'boom', 48, 48)
    names = [text['LOCA_' + n] for n in 'player1 player2 you enemy'.split()]; look = [color.rgb(c) + (255,) for c in color.Sets['Battle']]; sheet = Image.new('RGBA', (64, 25 * 8 * 88))
    for n in range(8 * 88):
        for (x, y), c in plate(n // 352, names[n // 88 % 4], n // 8 % 11, n % 8, 6 if n // 88 % 2 else 11).items(): sheet.putpixel((x, n * 25 + y), look[c])
    painted('Plate', sheet, [(0, y, 64, y + 25) for y in range(0, sheet.height, 25)], 'Battle')
    heads = color.paintIn('Menu', G(ART, 'menus/headings_80x16.png'), (0, 3, 1, 9)); painted('Head', heads, [(0, y, 80, y + 16) for y in range(48, 96, 16)], 'Menu')   # VICTORY, DEFEAT, DRAW
    _, y0, _, y1 = titles()[8].getbbox()   # the dust in front drifts: the game draws it over the picture
    head.append(f'constexpr uint8_t DustY = {y0}, DustH = {y1 - y0};   // the drifting layer: first row, height')

def screen(im):   # an index picture, 2 pixels a byte
    p = im.tobytes(); return bytes(a | b << 4 for a, b in zip(p[::2], p[1::2]))
Shock = {0: 9, 1: 8, 4: 8, 5: 13, 6: 9, 7: 13, 8: 13, 9: 0, 12: 0, 14: 0, 15: 8}   # Orm under power: light and dark swapped
# Mission 15, SHORT CIRCUIT: Pip above, Orm below, the signal between them (the game draws it). Finished screens in the story's colors, 64 steps of the
# moving lines each, in the order of Turn.h: ask, miss, hit, Orm under power, Orm calm, then the running signal with 1 to 10 blocks of time left.
HackLines = (1, 65, 34, 4, 1), (3, 7, 22, 2, 1), (5, 13, 14, 2, 2), (7, 95, 22, 2, 1), (9, 97, 34, 2, 1), (11, 63, 14, 2, 1), (13, 104, 22, 2, 1), (15, 99, 14, 2, 2), (17, 35, 34, 4, 1), (19, 32, 14, 2, 1)   # row (again after 20), start, length, speed, height
HackTop, HackLow, HackH, White, Green, Red = 12, 98, 30, 9, 10, 6
def hack(color, C, text):
    faces, RGB, out = C('portraits_56x80.png'), [color.rgb(v) for v in color.Sets['Story']], bytearray()
    def one(pip, orm, up, low, lines=(), left=0, shock=False, start=False):   # faces, words on the bands, lines between them, time left
        p, free = bytearray(128 * 128), bytearray(128 * 128)   # free: here the lines move
        def dot(x, y, c):
            if 0 <= x < 128 and 0 <= y < 128: p[y * 128 + x] = c; free[y * 128 + x] = 0
        def rect(x, y, w, h, c): [dot(i, j, c) for j in range(y, y + h) for i in range(x, x + w)]
        def write(t, x, y, size, c):   # letters of any size, 16 is normal
            ink = boxfont.picture(t, 128, 9, 0, 0).convert('L')
            for j in range(9 * size // 16 + 1):
                for i in range(boxfont.width(t) * size // 16):
                    if j * 16 // size < 9 and ink.getpixel((i * 16 // size, j * 16 // size)): dot(x + i, y + j, c)
        def say(t, x, y, size):   # in the middle of x, y, the lines keep clear of it
            t = boxfont.bold(t); w = boxfont.width(t) - 1; size = size or min(24, 64 * 16 // w); w = w * size // 16; x -= w // 2; y -= 7 * size // 32
            assert w <= 66, f'{t!r} is too wide'; rect(x - 4, y - 2, w + 9, 7 * size // 16 + 5, White); write(t, x, y, size, 0)
        def man(who, face, x, y, h):
            im = faces.crop((face * 56, who * 80, face * 56 + 56, who * 80 + h)); im = im.transpose(Image.FLIP_LEFT_RIGHT) if who == 5 else im
            for i, q in enumerate(im.getdata()):
                if q[3]: c = RGB.index(q[:3]); dot(x + i % 56, y + i // 56, Shock.get(c, c) if shock and who == 5 else c)
        for y, c in (HackTop, Green), (HackLow, Red):
            for j in range(HackH):
                for x in range(128): at = (y + j) * 128 + (x if y == HackTop else 127 - x); p[at] = c if x < 58 - j * 16 // HackH else White; free[at] = p[at] == White
        man(1, pip, 1, 0, 42); man(5, orm, 71, 85, 43)
        say(up, 93, HackTop + (10 if left else 15), 18 if left else 0); say(low, 34, HackLow + 15, 18 if left else 0)
        if left: rect(62, 30, 66, 10, White)   # no lines between the blocks
        for i in range(10 if left else 0):   # slanted blocks as in the charge bar of the battle
            for j in range(6): rect(66 + i * 6 + (5 - j) // 2, 32 + j, 4, 1, 8 if i >= left else Red if left <= 3 else Green)
        for i, l in enumerate(lines): write(l, 4 if start else 8, 48 + i * 10, 16, White)
        for t in range(64):
            q = p[:]
            for y, c, way in (HackTop, Green, -1), (HackLow, Red, 1):
                for v in range(HackH):
                    for a, first, n, speed, h in HackLines:
                        if a <= v % 20 < a + h:
                            for k in range(n):
                                at = (y + v) * 128 + (first + v // 20 * 47 + way * t * speed + k & 127)
                                if free[at]: q[at] = c
            if start:   # the prompt, right over Orm's band
                s = prompts.strip(text['LOCA_promptStart'], Green, t)
                for y in range(16):
                    for i, b in enumerate(s[y // 10 * 512 + y % 10 * 48:][:48]):
                        for x, c in ((32 + i * 2, b & 15), (33 + i * 2, b >> 4)):
                            if c != prompts.Clear: q[(y + 64) * 128 + x] = c
            out.extend(a | b << 4 for a, b in zip(q[::2], q[1::2]))
    T = lambda *names: [text['LOCA_hack' + n] for n in names]
    one(0, 0, *T('Pip', 'Orm'), T('Ask1', 'Ask2'), start=True)
    one(1, 1, *T('OhNo', 'Missed'), T('Miss1', 'Miss2'))
    one(2, 2, *T('Hit', 'Minus1'), T('All', 'One'))
    for shock in (True, False): one(2, 2, *T('Perfect', 'Minus3'), T('All', 'Three'), shock=shock)
    for left in range(1, 11): one(2, 0, *T('Hacking', 'Firewall'), left=left)
    return bytes(out)
def strips(at, const, color, ART):
    index = lambda im, s='Title': Image.frombytes('L', im.size, bytes(color.Index[s][p[:3]] if p[3] >= 128 else 0 for p in im.getdata()))
    out = bytearray()
    def add(name, data): const(name, at + len(out) // 512); out.extend(data + bytes(-len(data) % 512))
    backs = battle('backs', color, [(12 * 64, 0, 13 * 64, 107)])   # player 2's HQ keeps its color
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
