# Stand-in pictures for the start screen, the menus and the battle scene, made from the FX game's gray art. tools/dxcard.py puts them on the card.
import glob, os, re
from PIL import Image
import battleart
G = lambda ART, f: Image.open(os.path.join(ART, f)).convert('RGBA')
Lean, LeanY = (-6, 3, 4, 7, 10, 16, 0, 0), (-2, 2, 1, 2, 3, 5, 0, 0)   # titleLean and titleLeanY of Title.h (FX), pixels at full lean. The two dust layers drift, they do not lean
Drifts = (6,)   # the dust in front drifts: the game draws it over the picture. The dust at the back stands still in the picture (it drifted 1 pixel in 8 pictures)
def layers(ART): return [Image.open(f).convert('RGBA') for f in sorted(glob.glob(os.path.join(ART, 'menus/title-*.png')))]
def big(im, n=2): return im.resize((int(im.width * n), int(im.height * n)), Image.NEAREST)

def sprites(cells, color, ART, head):
    # the figures: kind and army, 4 idle steps, facing right. The game mirrors them
    sheet = battleart.gameSheet(battleart.snap(G(ART, 'battle/battleUnits_48x48.png')), battleart.snap(G(ART, 'battle/battleUnitsEnemy_48x48.png')))
    out = Image.new('RGBA', (48, 48 * 152))
    for side in range(2):
        for k in range(19):
            for s in range(4): out.paste(color.paint(sheet.crop((k * 48, (4 + s * 4 + side * 2) * 48, k * 48 + 48, (5 + s * 4 + side * 2) * 48)), color.Army[side]), (0, ((side * 19 + k) * 4 + s) * 48))
    keep = color.paint; color.paint = lambda im, c, water=(): im   # cells() paints: these are painted
    cells('Fighter', out, [(0, y, 48, y + 48) for y in range(0, out.height, 48)], 'Battle')
    color.paint = keep
    fx = G(ART, 'battle/battleFx_32x32.png'); cells('Effect', fx, [(x, 0, x + 32, 32) for x in range(0, 160, 32)], 'Battle')
    plates = Image.new('RGBA', (64, 17 * 8)); px = plates.load()   # a plate: a black bar to fill, the shields under it
    def rect(x, y, w, h, v):
        for j in range(y, y + h):
            for i in range(x, x + w): px[i, j] = (v, v, v, 255)
    for n in range(8):
        y = n * 17
        rect(0, y, 62, 11, 0); rect(0, y, 62, 1, 170); rect(0, y + 1, 61, 9, 85); rect(3, y + 3, 42, 6, 0)
        for i in range(n): rect(3 + i * 7, y + 11, 6, 5, 0); rect(4 + i * 7, y + 11, 2, 4, 255); rect(6 + i * 7, y + 11, 2, 4, 170)
    cells('Plate', plates, [(0, y, 64, y + 17) for y in range(0, 136, 17)], 'Battle')
    pinup = big(G(ART, 'menus/pinup_56x64.png').crop((0, 0, 56, 64)), 1.5); cells('Pinup', pinup, [(0, 0, 84, 96)], 'Menu')
    heads = G(ART, 'menus/headings_80x16.png'); cells('Head', heads, [(0, y, 80, y + 16) for y in range(0, 96, 16)], 'Menu')
    cells('MenuPlate', G(ART, 'menus/plates_80x16.png'), [(0, 0, 80, 16), (0, 16, 80, 32)], 'Menu')
    L = layers(ART); dust = Image.new('RGBA', (320, 128 * len(Drifts))); boxes, tops, highs = [], [], []
    for i, n in enumerate(Drifts):
        im = big(L[n]); b = im.getbbox(); tops.append(b[1]); highs.append(b[3] - b[1])
        dust.paste(im, (0, i * 128)); boxes += [(x, i * 128 + b[1], x + 64, i * 128 + b[3]) for x in range(0, 320, 64)]
    cells('Dust', dust, boxes, 'Menu')
    head.append(f'constexpr uint8_t DustY = {tops[0]}, DustH = {highs[0]};   // the drifting layer: first row, height')

def screen(im):   # an index picture, 2 pixels a byte
    p = im.tobytes(); return bytes(a | b << 4 for a, b in zip(p[::2], p[1::2]))
def strips(at, const, color, ART):
    index = lambda im, s='Menu': Image.frombytes('L', im.size, bytes(color.Index[s][p[:3]] if p[3] >= 128 else 0 for p in im.getdata()))
    out = bytearray()
    def add(name, data): const(name, at + len(out) // 512); out.extend(data + bytes(-len(data) % 512))
    paper = lambda im: color.paint(im, color.Paper)
    menu = big(G(ART, 'menus/menuBack_128x64.png')).crop((64, 0, 192, 128)); pinup = big(G(ART, 'menus/pinup_56x64.png').crop((0, 0, 56, 64)), 1.5)
    whole = menu.copy(); whole.paste(pinup, (0, 32), pinup)
    add('MenuStrip', screen(index(paper(menu))) + screen(index(paper(whole))))   # without and with the portrait: once it has slid in it costs nothing
    backs = G(ART, 'battle/battleBacks_64x64.png'); Sea, Sky = (0, 5, 13, 9), (0, 5, 13, 9)
    looks = [color.Grass, color.Grass, color.Rock, Sea, color.Shore, color.Road, color.Hill] + [color.House] * 6 + [Sky]
    add('BacksStrip', b''.join(screen(index(color.paint(big(backs.crop((i * 64, 0, i * 64 + 64, 64))).crop((32, 0, 96, 128)), looks[i]), 'Battle')) for i in range(14)))
    looks = [Sky, color.Grass, (0, 6, 14, 9), color.Paper, color.Army[0], color.Army[0], 0, color.Paper]
    number = lambda n: color.Index['Menu'][color.RGB[n]]
    L = []
    for i, im in enumerate(layers(ART)):
        if i in Drifts: L.append(None); continue
        im = big(im) if i < 7 else im
        L.append((index(color.paint(im, looks[i])), im.getchannel('A').point(lambda a: 255 * (a >= 128))))
    every = bytearray()
    for y in range(11):
        for x in range(33):
            im = Image.new('L', (128, 128), number(looks[0][2]))
            for i, l in enumerate(L):
                if i == 1: im.paste(number(looks[1][2]), (0, 118, 128, 128))   # under the ground layer when it leans up
                if l: im.paste(l[0], ((-96 if i < 7 else -16) + ((x * 4 - 64) * Lean[i] >> 6), (0 if i < 7 else 6) + ((y * 12 - 60) * LeanY[i] >> 6)), l[1])
            every += screen(im)
    add('TitleStrip', every)
    return bytes(out)
