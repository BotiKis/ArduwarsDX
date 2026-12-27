#!/usr/bin/env python3
# The shop's head, over the top bar's left strips: the shop's name in the day's place, below it the group of units the wheel stands in, with arrows for LEFT and RIGHT.
# Per army and once more in Sable's gray, group and way (from the left, from the right) Steps pictures: at rest, then how far the group's name still has to slide (Slides, as slideLeft in Turn.h). dxcard.py puts them on the card.
import boxfont
Clear, Black, White = 13, 0, 9
Shops = [('LOCA_workshop', ['LOCA_groupFoot', 'LOCA_groupVehicles', 'LOCA_groupTanks', 'LOCA_groupGuns']), ('LOCA_airport', ['LOCA_groupHelicopters', 'LOCA_groupPlanes']), ('LOCA_shipyard', ['LOCA_groupShips'])]
Slides = [0, 4, 8, 12, 24, 44]
Edge, Group, Far = 60, 88, 88   # where the upper strip's color ends, the lower one's, from one group's name to the next
def picture(shop, name, old, way, left, accent, arrows):   # 28 rows, 3 blocks of 10
    p = [[Clear] * 96 for _ in range(28)]
    def text(x, y, s, x0=0, x1=96):
        for ch in s:
            g = boxfont.Data[ord(ch) * 16:ord(ch) * 16 + 10]
            for j, r in enumerate(g[1:]):
                for i in range(8):
                    if r >> i & 1 and x0 <= x + i < x1: p[y + j][x + i] = Black
            x += g[0]
    for y in range(15): e = Edge - (y >> 1); p[y][:e + 6] = [accent] * e + [White] * 5 + [Black]
    p[1][Edge - 23:Edge - 8] = [White] * 15; p[13][3:19] = [White] * 16
    for y in range(15, 28): e = Group - (y - 15 >> 1); p[y][:e + 1] = [Black] * (e + 1) if y in (15, 27) else [accent] * e + [Black]
    text(4, 4, boxfont.bold(shop)); wide = lambda s: boxfont.width(boxfont.bold(s)) - 1; middle = (Group - 3) // 2
    assert wide(shop) < Edge - 9 and wide(name) <= Group - 26, f'{name} or {shop} is too long'
    for s, off in ((name, way * left), (old, way * (left - Far))):
        if off < Far and s and (left or s is name): text(middle - wide(s) // 2 + off, 17, boxfont.bold(s), 10, Group - 13)
    if arrows:
        for i in range(4):
            for j in range(-i, i + 1): p[21 + j][4 + i] = p[21 + j][Group - 9 - i] = White
    assert all(len(r) == 96 for r in p)
    rows = [bytes(a | b << 4 for a, b in zip(r[::2], r[1::2])) for r in p]
    return b''.join(b''.join(rows[j:j + 10]).ljust(512, b'\xdd') for j in (0, 10, 20))
def data(texts):
    return b''.join(picture(texts[shop], texts[g], texts[groups[(i - way) % len(groups)]], way, left, accent, len(groups) > 1)
                    for accent in (2, 15, 1) for shop, groups in Shops for i, g in enumerate(groups) for way in (-1, 1) for left in Slides)
if __name__ == '__main__':
    n = sum(len(g) for _, g in Shops); d = data({t: t[-6:] for s, g in Shops for t in (s, *g)}); assert len(d) == 3 * n * 2 * len(Slides) * 1536; print('shophead: test ok')
