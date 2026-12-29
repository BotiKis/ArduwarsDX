#!/usr/bin/env python3
"""The medals of the story: Easy, Normal, Hard. sources/medals/make.py of the workspace makes their two sheets: big for the name bar on the continent, small for its flags and the main menu.
bigs(), flags() -> rows of color numbers, in the story's colors: numbers Bronze and Gold are other colors there while no portrait shows (storyMap in Story.h).
Menu(head, data): .data the menu's pictures with room for the three metals in each entry's 16 colors (two colors that hardly differ become one, where a metal
is missing), .smalls the small medals, three for each entry's colors, .rows the small medal's top row in every picture of the menu's films (tileMenu in Title.h)."""
import os
from PIL import Image
import standin_colors as color
Here = os.path.dirname(os.path.abspath(__file__)); Art = os.path.join(Here, '../Assets/GamespritesColor/story')
Bronze, Gold = (4, (0xBB, 0x77, 0x33)), (14, (0xFF, 0xCC, 0x44))   # their color numbers on the continent
Metals = [Bronze[1], (0xB0, 0xBC, 0xCC), Gold[1]]
def sheet(f, w):   # -> its pictures as rows of colors, None see-through
    im = Image.open(os.path.join(Art, f)).convert('RGBA'); return [[[p[:3] if (p := im.getpixel((x, y)))[3] else None for x in range(k, k + w)] for y in range(w)] for k in range(0, im.width, w)]
Numbers = {**{color.rgb(v): i for i, v in enumerate(color.Sets['Story']) if i not in (Bronze[0], Gold[0])}, Bronze[1]: Bronze[0], Gold[1]: Gold[0]}
story = lambda pics: [[[None if p is None else Numbers[p] for p in r] for r in pic] for pic in pics]
def bigs(): return story(sheet('medals_40x40.png', 40))
def flags(): return story(sheet('medalsSmall_17x17.png', 17))

Center = 8   # the small one's middle row
Entries, Films, Come, Go = [0, 1, 2, 3, 5, 4], 82, [.55, .55, .75, .75, .9, .9, .97], [.3, .3]   # as in spikes/mainmenu/bakemenu.py of the workspace, which made the pictures
def top(saved, a, b, t):   # the first row of the medal: beside the word Story. From entry a to entry b, t of the way
    L = Entries[0 if saved else 1:]; lo = 14 if saved else 18; hi = 128 - lo * (len(L) - 1)
    high = lambda i: round(lo + (hi - lo) * ((i == a) * (1 - t) + (i == b) * t))
    y = high(0) if saved else 0; h = high(1)
    return (y + 1 - max(0, (24 - h) // 2) + 11 if b == 1 else y + (h >> 1) - 1) - Center
def rows(saved, e):   # 19 rows: at rest, then the 18 pictures of the ways (bakemenu.py: it goes down, up, comes from above, from below)
    L = Entries[0 if saved else 1:]
    if e not in L: return [128] * 19
    k = L.index(e); after, before = L[(k + 1) % len(L)], L[k - 1]
    return [top(saved, e, e, 0)] + [top(saved, e, o, t) for o in (after, before) for t in Go] + [top(saved, o, e, t) for o in (before, after) for t in Come]

far = lambda a, b: sum((x - y) ** 2 * w for x, y, w in zip(a, b, (3, 4, 2)))
class Menu:
    def __init__(self, head, data):
        n, self.data, self.smalls = head['numbers'], bytearray(data), []; self.rows = bytes(r & 255 for s in (0, 1) for e in range(6) for r in rows(s, e))
        for e in range(6):
            parts = [((head['bake'] + n['MenuFilm'] + (s * 6 + e) * Films * 16) * 512, Films * 8192) for s in (0, 1)] + [((head['strips']['EntryStrip'] + e * 16) * 512, 8192)]
            own = [int.from_bytes(data[e * 32 + i * 2:e * 32 + i * 2 + 2], 'little') for i in range(16)]; look = [((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31) for c in own]
            both = [sum(v) for v in zip(*([data[a:a + size].count(b) for b in range(256)] for a, size in parts))]; count = [sum(both[c << 4 | b] + both[b << 4 | c] for b in range(16)) for c in range(16)]
            keep, metal, to = {0, 9, 14}, [], list(range(16))
            for m in Metals:
                c = min((c for c in range(16) if c not in metal), key=lambda c: far(look[c], m))
                if far(look[c], m) > 9000 or c == 9:   # no such metal: the rarer of the two most alike makes room
                    _, c, other = min((far(look[a], look[b]) * count[a], a, b) for a in range(16) for b in range(16) if a != b and to[a] == a and to[b] == b and a not in keep | {*metal} and b not in metal)
                    to = [other if v == c else v for v in to]; count[other] += count[c]; look[c] = m; own[c] = m[0] >> 3 << 11 | m[1] >> 2 << 5 | m[2] >> 3
                metal.append(c)
            swap = bytes(to[v & 15] | to[v >> 4] << 4 for v in range(256))
            for a, size in parts: self.data[a:a + size] = self.data[a:a + size].translate(swap)
            self.data[e * 32:e * 32 + 32] = b''.join(c.to_bytes(2, 'little') for c in own)
            for k, m in enumerate(metal):
                near = {None: None, (17, 17, 34): 0, (255, 255, 255): 9, Bronze[1]: metal[0], (0x99, 0xAA, 0xBB): metal[1], Gold[1]: metal[2]}
                self.smalls.append([[near[p] if p in near else min((c for c in range(16) if c not in metal), key=lambda c: far(look[c], p)) for p in r] for r in sheet('medalsSmall_17x17.png', 17)[k]])
        self.data = bytes(self.data)

if __name__ == '__main__':   # the check: the rows stay beside the word, and every entry has three metals
    assert rows(0, 2)[0] == 0 and all(-12 < r < 118 for s in (0, 1) for e in range(1 - s, 6) for r in rows(s, e))
    import menupics; m = Menu(*menupics.load()); assert len(m.smalls) == 18 and len(m.rows) == 228
    bigs(), flags(); print('medals.py: ok')
