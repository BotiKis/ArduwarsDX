#!/usr/bin/env python3
# The maps on the map picker's finished screens (tools/standin/menus.xz), drawn anew from the maps as they are now: the big one, and the small ones on the dial.
# The screens, their colors and the places come from spikes/boxes/newcard.py (maps()) of the workspace, the empty screen is tools/standin/pickerback.png.
import functools, math, os
from PIL import Image
from pickslide import wheel, Accent, Here
Big, Small = (84, 60), {w: (w, w - 4) for w in (18, 20, 22, 25, 28)}   # the room of the big map, and of a small one by its width
def shrink(pic, room):   # a whole map, cut to its own pixels -> width, height, a color or None for each point
    im = pic.convert('RGB'); a = Image.new('L', im.size); a.putdata([0 if p == (0, 0, 0) else 255 for p in im.getdata()]); b = a.getbbox(); im, a = im.crop(b), a.crop(b)
    k = min(room[0] / im.width, room[1] / im.height); z = round(im.width * k), round(im.height * k); a = a.resize(z, Image.BOX).getdata()
    return (*z, [p if v > 120 else None for p, v in zip(im.resize(z, Image.BOX).getdata(), a)])
def sizes(pic): return {r: shrink(pic, r) for r in (Big, *Small.values())}
def unpack(b): return [v for q in b for v in (q & 15, q >> 4)]
def pack(p): return bytes(a | b << 4 for a, b in zip(p[::2], p[1::2]))
def data(menu, bytes_, maps):   # maps: sizes() of each map, in the order of the dial -> bytes_ with their pictures
    out = bytearray(bytes_); at, film = menu['strips']['DialStrip'] * 512, (menu['bake'] + menu['numbers']['PickFilm']) * 512; n = len(maps)
    colors = [(v >> 11 << 3, (v >> 5 & 63) << 2, (v & 31) << 3) for v in (int.from_bytes(bytes_[i:i + 2], 'little') for i in range(menu['numbers']['ColorsPicker'] * 32, menu['numbers']['ColorsPicker'] * 32 + 32, 2))]
    near = functools.cache(lambda p: min(range(14), key=lambda i: sum(((a & m) - b) ** 2 for a, b, m in zip(p, colors[i], (0xF8, 0xFC, 0xF8)))))   # not the two accents
    back = list(Image.open(os.path.join(Here, 'standin/pickerback.png')).convert('L').tobytes()); old = [unpack(bytes_[at + i * 8192:at + i * 8192 + 8192]) for i in range(n * 4)]
    free = lambda i: any(s[i] == back[i] for s in old) or len({s[i] for s in old}) > 1   # not the strip under the dial's end
    big = [y * 128 + x for y in range(18, 88) for x in range(40, 128) if not wheel(x, y)]
    dial = [y * 128 + x for y in range(128) for x in range(46) if wheel(x, y) and back[y * 128 + x] != Accent and free(y * 128 + x)]
    def on(s, isl, cx, cy, where):
        w, h, points = isl; x0, y0 = cx - w // 2, cy - h // 2
        for i, p in enumerate(points):
            x, y = x0 + i % w, y0 + i // w
            if p and 0 <= x < 128 and 0 <= y < 128 and y * 128 + x in where: s[y * 128 + x] = near(p)
    bigSet, dialSet = set(big), set(dial)
    for j, was in enumerate(old):
        k, step = divmod(j, 4); f = step / 4; s = was[:]
        for i in big + dial: s[i] = back[i]
        on(s, maps[(k + (step > 1)) % n][Big], 85, 50, bigSet)
        for i in range(k - 5, k + 7):
            d = i - k - f; a = math.radians(d * 15 + 2 * max(-1, min(1, d))); x, y = round(-46 + 74 * math.cos(a)), round(64 + 74 * math.sin(a)); w = min(Small, key=lambda w: abs(w - 18 - 10 * max(0, 1 - abs(d))))
            if -12 < y < 140: on(s, maps[i % n][Small[w]], x, y, dialSet)
        out[at + j * 8192:at + j * 8192 + 8192] = pack(s)
        new = [i for i in dial if 88 * 128 <= i < 112 * 128 and s[i] != was[i]]   # the 24 rows whose lines move, 64 steps of them
        for t in range(64):
            b = film + (j * 192 + t * 3) * 512; r = unpack(out[b:b + 1536])
            for i in new: assert r[i - 88 * 128] == was[i], 'the picker looks different now'; r[i - 88 * 128] = s[i]
            out[b:b + 1536] = pack(r)
    return bytes(out)
