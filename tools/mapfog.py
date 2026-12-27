#!/usr/bin/env python3
"""The fog of the fog machine: the Map Builder's Clouds. They hover above everything on a map, units too. Looks only.
A cloud is a gray picture with soft see-through (Assets/GamespritesColor/map/clouds/, light and thickness in 16 steps of 17). It covers every second pixel, clouds on each other
a little more, so what is under them can be told apart. The dots stand still on the map, the clouds drift under them.
MapBuilder/fog.js does the same for the Map Builder: change both. Check: python3 tools/mapfog.py"""
import json, os, subprocess, tempfile, xml.etree.ElementTree as ET
from PIL import Image, ImageOps
import mapconv, standin_colors as color

Over = 127   # the depth of these pixels: in front of every unit (slabs in dxcard.py)
Steps = 8    # so many finished pictures of a map with clouds, 2 pixels further in each, the game shows them back and forth (drawMap in MapDraw.h)
Shades = ((255, 255, 255), (170, 204, 238), (136, 153, 170), (68, 102, 136)); Lights = (.72, .42, .16)   # a cloud's colors on the map, each from this light on
B8 = [[0]]   # the order in which the pixels of 8 x 8 are covered
for _ in range(3): B8 = [[4 * v for v in r] + [4 * v + 2 for v in r] for r in B8] + [[4 * v + 3 for v in r] + [4 * v + 1 for v in r] for r in B8]

def objects(tmx): return ET.parse(tmx).getroot().findall("objectgroup[@name='Clouds']/object")
def steps(tmx): return Steps if objects(tmx) else 1   # how many pictures the map needs

def load(tmx, h):   # -> (picture, left, top) of the clouds of a map h tiles high, back to front
    out = []
    for o in objects(tmx):
        im = Image.open(os.path.join(color.ColorArt, 'clouds', f'cloud-{int(o.get("name"))}.png')); x, y = float(o.get('x')), float(o.get('y'))
        if o.find("properties/property[@name='mirror']") is not None: im = ImageOps.mirror(im)
        out.append((x + y, im, round(x - y + h * 24 - im.width / 2), mapconv.sceneryPlace(x, y, h)[1] + 48 - im.height))
    return [e[1:] for e in sorted(out, key=lambda e: e[0])]

def paint(pic, depth, clouds, step, left=0, top=0):   # draws them into the map picture and its depth, at a step of their way. Neighbors drift against each other. left, top: where the map picture begins in it
    if not clouds: return
    W, H = pic.size; thick, lit, seen = [0.0] * (W * H), [0.0] * (W * H), [0.0] * (W * H)
    for i, (im, x, y) in enumerate(clouds):
        x += left + (2 * step - 7 if i & 1 else 7 - 2 * step); y += top; p = im.load()
        for v in range(max(0, -y), min(im.height, H - y)):
            for u in range(max(0, -x), min(im.width, W - x)):
                l, a = p[u, v]; n = (y + v) * W + x + u
                if not a: continue
                a = (a + 8) // 17; k = .8 * a / 15   # the light is mostly that of the cloud on top
                thick[n] += a / 15; lit[n] = lit[n] * (1 - k) + k * ((l + 8) // 17 * 17 - 100) / 135; seen[n] = seen[n] * (1 - k) + k
    p, d = pic.load(), depth.load()
    for n, r in enumerate(thick):
        if not r: continue
        x, y = n % W, n // W; u, v = x - left, y - top
        if (r * .5 if r < 1 else min(.5 + (r - 1) * .16, .74)) * 64 <= B8[v & 7][u & 7] + .5: continue   # one covers half of the pixels, a pile never more than 3 of 4
        l = lit[n] / seen[n] + (B8[(v >> 1) + 3 & 7][(u >> 1) + 5 & 7] / 64 - .5) * .16   # a little rough between two shades
        p[x, y] = Shades[sum(l < q for q in Lights)] + (255,); d[x, y] = Over

Out = [color.INDEX[c] for c in Shades]   # their numbers on the map: of each exactly one of the two low bits is set (rowClouds in MapDraw.h)
def layers(clouds, W, H, left, top):
    """The clouds as the game lays them over the map while it draws (rowClouds in MapDraw.h): two layers that slide against each other, every second cloud in each, the second one
    on top. A row has a number for every second pixel, 0: no cloud. Pixel 2 * i + (row & 1), as if the layer stood 7 pixels left of its middle: the game moves it 0 to 14 pixels
    to the right. + 16: never seen, the other layer covers it all the way. -> the two, and for every second pixel of the map 1 where clouds cover it all the way."""
    out = []; n = W // 2
    for k in 0, 1:
        thick, lit, seen = [0.0] * (n * H), [0.0] * (n * H), [0.0] * (n * H)
        for im, x, y in clouds[k::2]:
            x += left - 7; y += top; p = im.load()
            for v in range(max(0, -y), min(im.height, H - y)):
                odd = y + v & 1; first = max(0, -x); first += (x + first ^ odd) & 1
                for u in range(first, min(im.width, W - x), 2):
                    l, a = p[u, v]; at = (y + v) * n + (x + u >> 1)
                    if not a: continue
                    a = (a + 8) // 17; q = .8 * a / 15
                    thick[at] += a / 15; lit[at] = lit[at] * (1 - q) + q * ((l + 8) // 17 * 17 - 100) / 135; seen[at] = seen[at] * (1 - q) + q
        rows = bytearray(n * H)
        for at, r in enumerate(thick):
            if not r: continue
            y = at // n; u, v = at % n * 2 + (y & 1) - left, y - top
            if min(r, 1) * 32 <= B8[v & 7][u & 7] + .5: continue
            l = lit[at] / seen[at] + (B8[(v >> 1) + 3 & 7][(u >> 1) + 5 & 7] / 64 - .5) * .16
            rows[at] = Out[sum(l < q for q in Lights)]
        out.append(rows)
    under, over = out; always = bytearray(n * H); there = bytes(1) + b'\1' * 255
    for y in range(H):   # a row as one number, a byte each: moved by whole bytes
        a, b = (int.from_bytes(q[y * n:y * n + n].translate(there), 'little') for q in out); hid = both = (1 << 8 * n) - 1
        if not a | b: continue
        for t in range(8):
            d = (7 - 2 * t) * 8; hid &= b >> d if d > 0 else b << -d
            both &= a << (7 - t) * 8 | b << t * 8
        hid = (hid & a).to_bytes(n, 'little'); always[y * n:y * n + n] = both.to_bytes(n, 'little')
        if any(hid): under[y * n:y * n + n] = bytes(v + 16 * h for v, h in zip(under[y * n:y * n + n], hid))
    return bytes(under), bytes(over), bytes(always)

def test():
    cloud = Image.new('LA', (40, 30)); cloud.putdata([(min(15, (x + y) // 4) * 17, max(0, 15 - ((x - 20) ** 2 + (y - 15) ** 2) // 14) * 17) for y in range(30) for x in range(40)])
    clouds = [(cloud, -9, 3), (ImageOps.mirror(cloud), 14, -6), (cloud, 22, 2), (cloud, 30, 21)]
    for step in (0, 5):
        pic, depth = Image.new('RGBA', (64, 40), (1, 2, 3, 255)), Image.new('L', (64, 40)); paint(pic, depth, clouds, step)
        mine = [p[:3] if d == Over else None for p, d in zip(pic.getdata(), depth.getdata())]
        assert 300 < sum(m is not None for m in mine) < 1700 and all(m is None or m in color.INDEX for m in mine)
        job = json.dumps([[{'data': {'width': im.width, 'height': im.height, 'data': list(im.convert('RGBA').tobytes())}, 'x': x, 'y': y} for im, x, y in clouds], 64, 40, step])
        js = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../MapBuilder/fog.js')
        run = 'const { fogDots } = new Function(require("fs").readFileSync(process.argv[1], "utf8") + ";return { fogDots };")(), j = JSON.parse(require("fs").readFileSync(0)); console.log(JSON.stringify([...fogDots(...j)]))'
        d = json.loads(subprocess.run(['node', '-e', run, js], input=job, capture_output=True, text=True, check=True).stdout)
        assert mine == [tuple(d[i:i + 3]) if d[i + 3] else None for i in range(0, len(d), 4)], 'the Map Builder shows other dots'
    import dxcard   # a map file with clouds: the rest of the map stays as it is
    gray, _, buildings = dxcard.mapArt(dxcard.MAPS); path = os.path.join(dxcard.MAPS, 'Story/01-first-light.tmx')   # one without clouds
    with tempfile.NamedTemporaryFile('w', suffix='.tmx') as f:
        f.write(open(path).read().replace('</map>', '<objectgroup id="7" name="Clouds"><object id="1" name="2" x="60" y="84"><properties><property name="mirror" type="bool" value="true"/></properties><point/></object>'
                '<object id="2" name="5" x="60" y="60"><point/></object></objectgroup></map>')); f.flush()
        assert mapconv.loadMap(f.name, gray, buildings) == mapconv.loadMap(path, gray, buildings) and mapconv.mapGoal(f.name) == mapconv.mapGoal(path)
        small, long = load(f.name, 14); art = lambda n: Image.open(os.path.join(color.ColorArt, 'clouds', f'cloud-{n}.png'))
        assert small[0].tobytes() == art(5).tobytes() and long[0].tobytes() == ImageOps.mirror(art(2)).tobytes() and steps(f.name) == Steps and steps(path) == 1
    print('mapfog: test ok')

if __name__ == '__main__': test()
