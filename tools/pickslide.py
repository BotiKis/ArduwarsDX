#!/usr/bin/env python3
# The map picker slides sideways to the next category (LEFT, RIGHT), as the shop does: whole finished screens, taken apart from the picker's own (tools/standin/menus.xz) and put
# together again over the empty one (tools/standin/pickerback.png, spikes/wheels/pickerback.py of the workspace). For each place on the dial, LEFT then RIGHT, Steps screens.
import os
from PIL import Image
Here = os.path.dirname(os.path.abspath(__file__))
Slides, Far = [4, 8, 12, 24, 44], 72   # what is left to slide in each screen, of Far. dial (Title.h) plays them from the last one back. As in the shop (slideLeft in Turn.h)
Black, White, Accent = 0, 9, 14
wheel = lambda x, y: (x + 46) ** 2 + (y - 64) ** 2 < 91 ** 2
disc = lambda x, y: (x - 28) ** 2 + (y - 64) ** 2 < 13.5 ** 2
def spans(d):   # rows of points, without holes
    rows = {}
    for x, y in d: rows.setdefault(y, []).append(x)
    return [(x, y) for y, r in rows.items() for x in range(min(r), max(r) + 1)]
def parts(s, back):   # one resting screen, rows of 128 colors
    head = [x for x in range(128) if s[9][x] == Accent]; a, b = head[3], head[-4]   # between the two arrows
    out = dict(screen=s, strip=head[0] - 13, clip=(a + 2, b - 1), word=[(x, y) for y in range(4, 16) for x in range(a + 1, b) if s[y][x] == White])
    out['map'] = [(x, y) for x, y in spans([(x, y) for y in range(17, 88) for x in range(40, 128) if not wheel(x, y) and s[y][x] != back[y][x]]) if not wheel(x, y)]
    out['small'] = spans([(x, y) for y in range(128) for x in range(46) if wheel(x, y) and s[y][x] != back[y][x]])
    return out
def frame(old, new, way, left, back, edge):
    p = [r[:] for r in back]; s = new['screen']
    move = lambda far: ((old, round(way * (left - Far) * far / Far)), (new, round(way * left * far / Far)))
    for part, d in move(88):
        for x, y in part['map']:
            if x + d < 128 and not wheel(x + d, y) and x + d >= 0: p[y][x + d] = part['screen'][y][x]
    for part, d in move(46):
        for x, y in part['small']:
            if x + d >= 0 and wheel(x + d, y) and back[y][x + d] != Accent and (disc(x + d, y) or not 48 < y < 80): p[y][x + d] = part['screen'][y][x]
    for y in range(2, 18):   # the category
        for x in range(new['strip'], 128): p[y][x] = s[y][x]
    for x, y in new['word']: p[y][x] = Black
    for part, d in move(Far):
        for x, y in part['word']:
            if new['clip'][0] <= x + d <= new['clip'][1]: p[y][x + d] = White
    for y in range(88, 128):   # the map's name and its size
        e = edge[y]; p[y][46:] = s[y][46:]
        if not e: continue
        for x in range(e, 128):
            p[y][x] = White if y < 112 else Black
            for part, d in move(Far):
                if e <= x - d < 128: p[y][x] = part['screen'][y][x - d]
    return b''.join(bytes(a | b << 4 for a, b in zip(r[::2], r[1::2])) for r in p)
def data(menu, bytes_, targets):   # targets: per place on the dial the first place of the category before and after
    flat = list(Image.open(os.path.join(Here, 'standin/pickerback.png')).convert('L').tobytes()); back = [flat[y * 128:y * 128 + 128] for y in range(128)]
    def rows(at, n): b = bytes_[at * 512:at * 512 + n * 64]; return [[v for q in b[y * 64:y * 64 + 64] for v in (q & 15, q >> 4)] for y in range(n)]
    made, edge = [], [0] * 128
    for k in range(len(targets)):
        s = rows(menu['strips']['DialStrip'] + k * 64, 128); plain = s[88:112]
        s[88:112] = rows(menu['bake'] + menu['numbers']['PickFilm'] + k * 4 * 192, 24); made.append(parts(s, back))   # with its lines
        if not k:
            for y in range(91, 107): edge[y] = max([x for x in range(128) if plain[y - 88][x] == Accent], default=-1) + 1
            for y in range(112, 125): edge[y] = 60
    assert all(len(m['word']) > 30 and len(m['map']) > 500 and len(m['small']) > 300 for m in made), 'the picker looks different now'
    return b''.join(frame(made[k], made[to], way, left, back, edge) for k, t in enumerate(targets) for way, to in zip((-1, 1), t) for left in Slides)
