# Stand-in pictures for the start screen, the menus and the battle scene, made from the FX game's gray art. tools/dxcard.py puts them on the card.
import glob, os, re
from PIL import Image
import battleart
G = lambda ART, f: Image.open(os.path.join(ART, f)).convert('RGBA')
Lean, LeanY = (-6, 3, 4, 10, 16, 0), (-2, 2, 1, 3, 5, 0)   # the start screen's layers sky, ground, smoke, soldiers, tank, logo: pixels at full lean
S = lambda f: Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin', f + '.png')).convert('RGBA')   # stand-ins, already in their screen's colors
def titles(): return [S(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/title-*.png')))]   # 6 layers of 160x144, the screen is their middle, then the drifting dust
def big(im, n=2): return im.resize((int(im.width * n), int(im.height * n)), Image.NEAREST)

def sprites(cells, color, ART, head):
    # the battle scene: stand-ins in tools/standin/, already in the battle's colors, made by spikes/battle/make.py of the workspace.
    # the figures: army, kind, 4 idle steps, facing right (the game mirrors them). The ships: army, kind, 4 steps, large. The plates: army, health 0-10, 0-7 shields
    def painted(*a): keep = color.paint; color.paint = lambda im, c, water=(): im; cells(*a); color.paint = keep   # cells() paints: these are painted
    def sheet(name, f, w, h): im = S('battle-' + f); painted(name, im, [(x, y, x + w, y + h) for y in range(0, im.height, h) for x in range(0, im.width, w)], 'Battle')
    sheet('Fighter', 'units', 48, 48); sheet('Ship', 'ships', 64, 96); sheet('Effect', 'fx', 32, 32); sheet('Boom', 'boom', 48, 48); sheet('Plate', 'plates', 64, 25)
    heads = color.paintIn('Menu', G(ART, 'menus/headings_80x16.png'), (0, 3, 1, 9)); painted('Head', heads, [(0, y, 80, y + 16) for y in range(48, 96, 16)], 'Menu')   # VICTORY, DEFEAT, DRAW
    dust = titles()[6]; _, y0, _, y1 = dust.getbbox()   # the dust in front drifts: the game draws it over the picture
    painted('Dust', dust, [(x, y0, x + 64, y1) for x in range(0, 320, 64)], 'Title')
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
    L = [(index(im), im.getchannel('A')) for im in titles()[:6]]
    every = bytearray()
    for y in range(11):
        for x in range(33):
            im = Image.new('L', (128, 128))
            for i, (l, a) in enumerate(L): im.paste(l, (-16 + ((x * 4 - 64) * Lean[i] >> 6), -8 + ((y * 12 - 60) * LeanY[i] >> 6)), a)
            every += screen(im)
    add('TitleStrip', every)
    return bytes(out)
