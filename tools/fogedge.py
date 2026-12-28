#!/usr/bin/env python3
"""ArduwarsDX/FogEdge.h: how a tile that is seen fades where fog lies beside it. The dots of 16 edges, 48 x 24 pixels each. rowGround in MapDraw.h lays them over each other."""
from math import hypot
from pathlib import Path
Dots = (0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5)   # Bayer. The lowest 8 are the fog's own black checker, so the fade runs into the fog without a seam. It fits to every tile
Fade, Front, Bend = .67, .2, .5   # in tiles: how far a tile fades, the same at the two front sides of one with something tall, how round a corner is
sides = [lambda u, v: u, lambda u, v: v, lambda u, v: 1 - u, lambda u, v: 1 - v]   # how far away: the tile at the upper left (a column less), upper right (a row less), lower right, lower left
def both(i):   # side i and the next one, with a round corner
    def far(u, v):
        x, y = sides[i](u, v), sides[(i + 1) % 4](u, v)
        return min(x, y, Bend - hypot(Bend - x, Bend - y)) if x < Bend and y < Bend else min(x, y)
    return far
def corner(i): return lambda u, v: hypot(sides[i](u, v), sides[(i + 1) % 4](u, v))   # only the tile across the corner between them
Edges = [(f, Fade) for f in sides + [both(i) for i in range(4)] + [corner(i) for i in range(4)]] + [(f, Front) for f in (sides[2], sides[3], both(2), corner(2))]
def row(far, fade, y, half):   # 24 pixels: the ones in the dark color, the black ones
    dark = black = 0
    for x in range(half * 24, half * 24 + 24):
        a, b = x - 24 + 2 * y, 2 * y - x + 23
        if not (0 <= a < 48 and 0 <= b < 48): continue   # another tile
        d = far((a + .5) / 48, (b + .5) / 48); fog = min(max(1 - d / fade, 0), 1); n = Dots[y & 3][x & 3]
        if fog * 32 > n + .5: dark |= 1 << x % 24   # first the colors get dark
        if n < 8 and (fog == 1 or fog * 16 - 8 > n + .5): black |= 1 << x % 24   # then the dots come
    return f'{{0x{dark:X},0x{black:X}}}'
out = Path(__file__).resolve().parents[1] / 'ArduwarsDX/FogEdge.h'
out.write_text('#pragma once\n// Made by tools/fogedge.py. Do not edit. How a seen tile fades beside the fog: 4 sides, 4 times two sides that meet, 4 corners, 4 for a tile with something tall. For each row its left and its\n'
    '// right half: the pixels in their dark color, the black ones.\nstatic const uint32_t fogEdge[16][24][2][2] = {\n'
    + ''.join('{' + ','.join('{' + row(f, w, y, 0) + ',' + row(f, w, y, 1) + '}' for y in range(24)) + '},\n' for f, w in Edges) + '};\n')
