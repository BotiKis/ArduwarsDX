# Packs all data of Arduwars DX (CHGame) into one file for the SD card.
# usage: python3 tools/dxcard.py [MAP ...]     the maps to play outside the story, without .tmx, default: all   (needs Pillow)
#        python3 tools/dxcard.py --test        runs its own check
# Reads Assets/, writes ArduwarsDX/sdcard/AWDATA.BIN, an empty AWSAVE.BIN and ArduwarsDX/card.h (the places in it).
#
# A card block is 512 bytes and takes about 1 ms, so the file is laid out by what is read together:
# - data (block 0 on): the texts and the map records, read byte by byte in windows of 128 bytes (Card.h, FX::seekData).
# - pieces (block PieceBlock on): every sprite, 2 pieces of up to 224 bytes in a block, so one read brings a whole unit
#   picture. A piece: cells of 8 pixels per row, rows, x, y (int8), its 7 colors out of the 16 (4 bits each, the first
#   nibble unused), then 3 bits a pixel (0 see-through), 3 bytes a cell. A bigger picture is cut into pieces.
#   Units first, 2 places each (one block): picture = ((side * 21 + kind) * 2 + back) * 8 + step. The left facings are mirrored by the game.
#   Color sheets: Assets/GamespritesColor/map/unitsAldren_24x24.png and unitsEnemy_24x24.png, drawn without an outline: it is added here, white,
#   1 pixel outside. A side without a color sheet gets the gray one of Gamesprites/units, painted, with the outline it has.
# - the map picture, 4 bits a pixel, five times, so whatever is needed again takes few reads:
#   V: blocks 4 wide, 256 high. H: 256 wide, 4 high (the new edge of a pan). S: 32 x 32 (any rectangle).
#   U: one block per tile, the 26 x 39 pixels a unit on it can cover. C: two blocks per tile, the 48 x 24 of the cursor.
# - the nets of the screens made of finished pictures (nets.py), in the data part: where each button leads.
# - the songs (block MusicBlock on), made by songs.py from Assets/Music/tunes.txt, 16 pieces of 32 bytes a block.
import glob, lzma, multiprocessing, os, re, struct, subprocess, sys, tempfile
from PIL import Image, ImageChops, ImageOps
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mapconv, mapfog, unitsheet, arrowart
import standin_colors as color
import story, songs, screens, boxfont, continentwater, menupics, charpics, prompts, shophead, pickmaps, pickslide, features, nets, talk, medals

ROOT = os.path.dirname(HERE)
MAPS, ART = os.path.join(ROOT, 'Assets/MapData'), os.path.join(ROOT, 'Assets/Gamesprites')
GAME = os.path.join(ROOT, 'ArduwarsDX')
Kinds = 21   # as KindCount (Match.h): the rows of all color unit sheets, map and battle, have the game's order. The gray sheets of unitsheet.py stay at 19: they have no Ram and no Mortar
MaxPiece, Left, Top = 224, 48, 24   # Left, Top: the map picture starts this far left of and above tile (0, 0)'s picture

def indexes(im, s='Map'):   # rows of palette numbers in the colors of screen s (standin_colors.Sets), None where see-through
    px = im.load()
    return [[None if px[x, y][3] < 128 else color.Index[s][px[x, y][:3]] for x in range(im.width)] for y in range(im.height)]

def pieces(rows, x0=0, y0=0):
    ys = [y for y, r in enumerate(rows) if any(v is not None for v in r)]
    if not ys: return [bytes(8)]
    rows, y0 = rows[ys[0]:ys[-1] + 1], y0 + ys[0]
    xs = [x for r in rows for x, v in enumerate(r) if v is not None]
    a, w = min(xs), (max(xs) - min(xs) + 8) // 8
    rows = [(r + [None] * 8)[a:a + w * 8] for r in rows]
    rows = [r + [None] * (w * 8 - len(r)) for r in rows]
    used = sorted({v for r in rows for v in r if v is not None})
    if 8 + 3 * w * len(rows) > MaxPiece or len(used) > 7:
        if len(rows) == 1: raise ValueError('a picture row has more than 7 colors')
        fit = min((MaxPiece - 8) // (3 * w), len(rows) - 1) if len(used) <= 7 else len(rows) // 2
        return pieces([r[:] for r in rows[:fit]], x0 + a, y0) + pieces([r[:] for r in rows[fit:]], x0 + a, y0 + fit)
    out = bytearray([w, len(rows), (x0 + a) & 255, y0 & 255]) + sum(v << 4 * (i + 1) for i, v in enumerate(used)).to_bytes(4, 'little')
    for r in rows:
        for b in range(w): out += sum((0 if v is None else used.index(v) + 1) << 3 * i for i, v in enumerate(r[b * 8:b * 8 + 8])).to_bytes(3, 'little')
    return [bytes(out)]

def unitRows(side, kind, col):   # a unit picture with its white outline: rows of palette numbers from x -1, y -1 on
    row = kind
    name = ('unitsAldren', 'unitsEnemy')[side] + '_24x24.png'
    path = os.path.join(ROOT, 'Assets/GamespritesColor/map', name)
    if not os.path.exists(path):
        im = unitsheet.load(os.path.join(ART, 'units', name)).crop((col * 24, kind * 24, col * 24 + 24, kind * 24 + 24))
        return [[None] * 26] + [[None] + r + [None] for r in indexes(color.paint(im, color.Army[side]))] + [[None] * 26]
    where = f'{name}, row {row + 1}, column {col + 1}'
    im = Image.open(path).convert('RGBA')
    if im.size != (384, 24 * Kinds): sys.exit(f'{name} is {im.size[0]}x{im.size[1]}, it must be 384x{24 * Kinds}: a row per unit')
    im = im.crop((col * 24, row * 24, col * 24 + 24, row * 24 + 24))
    odd = {p[:3] for p in im.getdata() if p[3] >= 128} - set(color.Index['Map'])
    if odd: sys.exit(f'{where}: not colors of the map: ' + ', '.join('#%02X%02X%02X' % c for c in odd))
    rows = indexes(im)
    if not any(v is not None for r in rows for v in r): sys.exit(f'{where} is empty')
    if any(r[i:i + 4] == [13] * 4 for r in rows for i in range(21)): sys.exit(f'{where}: 4 pixels of water blue side by side would get sun glints')
    return outline(rows, 13 <= kind < 17)

def outline(rows, plane=False):   # a plane has no room for it above its first row (the map under it, U, ends there)
    h, w = len(rows), len(rows[0])
    at = lambda x, y: rows[y][x] if 0 <= x < w and 0 <= y < h else None
    ring = lambda x, y: 9 if (y >= 0 or not plane) and any(at(x + a, y + b) is not None for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))) else None
    return [[ring(x, y) if at(x, y) is None else at(x, y) for x in range(-1, w + 1)] for y in range(-1, h + 1)]

def fewest(rows):   # a big colorful picture: cut in two from top to bottom where that takes the fewest pieces, each half in rows as long as 7 colors and the room last
    def stack(rows, x0):
        out, y = [], 0
        while y < len(rows):
            n = len(rows) - y
            while True:
                part = [r[:] for r in rows[y:y + n]]; used = {v for r in part for v in r if v is not None}
                xs = [x for r in part for x, v in enumerate(r) if v is not None]
                if len(used) <= 7 and (not xs or 8 + 3 * ((max(xs) - min(xs) + 8) // 8) * n <= MaxPiece): break
                n -= 1
                if not n: return None
            if xs: out += pieces(part, x0, y)
            y += n
        return out
    cuts = [stack(rows, 0)]
    for k in range(8, len(rows[0]) - 7, 4):
        a, b = stack([r[:k] for r in rows], 0), stack([r[k:] for r in rows], k)
        cuts.append(None if a is None or b is None else a + b)
    return min((c for c in cuts if c), key=len)

def paint(parts, w, h, x0=0, y0=0):   # the check: pieces back to rows
    out = [[None] * w for _ in range(h)]
    for p in parts:
        bw, n, x, y = p[0], p[1], p[2] - (p[2] > 127) * 256, p[3] - (p[3] > 127) * 256
        for j in range(n):
            for i in range(bw * 8):
                v = int.from_bytes(p[8 + (j * bw + i // 8) * 3:][:3], 'little') >> i % 8 * 3 & 7
                if v: out[y - y0 + j][x - x0 + i] = p[4 + v // 2] >> v % 2 * 4 & 15
    return out

Clouds = ((520, 82), (568, 84), (612, 84), (487, 42), (535, 42), (583, 42))   # the clouds of the overworld
SlabLeft, SlabTop = 48, 44   # black columns left of and rows above the map picture: the camera goes no further (updateMapView in MapView.h)
def slabs(pic, depth, w, h, s='Map', clouds=()):
    """The map picture as the game reads it (MapDraw.h): a slab every 48 pixels, 176 wide: 7 columns of 24 pixels and 8 more. A row is 136 bytes:
    88 bytes of colors, 2 pixels each, then for each column 2 x 3 bytes, bit 0 and bit 1 of a number for each pixel: how many diagonals in front of the
    tile whose ground is there the tile stands that the thing on the pixel belongs to (0: the ground, 3: 3 and more). Of the last column only the first
    8 pixels count: its other 2 bytes at the end are a byte that says which columns have such things and one for those a unit shows through.
    clouds: what mapfog.load gives. Behind each row then lie, for packRow, its clouds (mapfog.layers), a byte for every second pixel, 96 from 16 pixels left of the slab on.
    -> the slabs one behind the other, the rows of one."""
    wide, rows = (w + h) * 24, (SlabTop + (w + h) * 12 + 63 + 3) // 4 * 4
    count = (wide + 16) // 48
    W = count * 48 + 144
    known = {**color.Index[s], (0, 0, 0): 0}
    def frame(im, mode): out = Image.new(mode, (W, rows)); out.paste(im, (SlabLeft, SlabTop)); return out
    pic, depth = (im and frame(im.crop((0, 0, wide, min(im.height, rows - SlabTop))), im.mode) for im in (pic, depth))
    idx = bytes(known[v] for v in pic.convert('RGB').getdata())
    either = lambda a, b: (int.from_bytes(a, 'little') | int.from_bytes(b, 'little')).to_bytes(len(a), 'little')
    colors = either(idx[::2], idx[1::2].translate(bytes(v << 4 & 255 for v in range(256))))
    if depth:
        ground = Image.new('L', (W, rows))   # the diagonal of the tile whose ground is there, + 8, as the game cuts it
        edge = [Image.new('L', (24, 12)) for _ in range(2)]
        for y in range(12):
            for x in range(24): edge[0].putpixel((x, y), 255 * (x < 2 * y)); edge[1].putpixel((x, y), 255 * (x >= 24 - 2 * y))
        cut = [Image.new('L', (W, 12)) for _ in range(2)]
        for k in range(W // 24): cut[k & 1].paste(edge[0], (k * 24, 0)); cut[k & 1 ^ 1].paste(edge[1], (k * 24, 0))
        for d in range(-6, w + h + 8):   # column 0 of the frame is the map's column -2 - (h - 1)
            y = d * 12 + 28 + SlabTop
            ground.paste(max(d + 8, 0), (0, y, W, y + 12)); ground.paste(max(d + 9, 0), (0, y, W, y + 12), cut[(d + h - 1) & 1])
        code = ImageChops.subtract(depth.point(lambda v: v & 127), ground).point(lambda v: min(v, 3))
    else: depth = code = Image.new('L', (W, rows))
    turned = bytes(int(f'{v:08b}'[::-1], 2) for v in range(256))
    plane = [code.point(lambda v, b=b: 255 * (v >> b & 1)).convert('1', dither=0).tobytes().translate(turned) for b in (0, 1)]
    seen = ImageChops.darker(code, depth.point(lambda v: v >> 7)).point(lambda v: 255 * v).convert('1', dither=0).tobytes()
    cols = W // 24; n = cols * rows
    bits = bytearray(n * 6)
    for j in range(3): bits[j::6] = plane[0][j::3]; bits[3 + j::6] = plane[1][j::3]
    def flags(a):   # a: 3 or 6 bytes a column. For each column: a bit for each of the 8 from it on that is not empty
        step = len(a) // n; one = bytes(n)
        for j in range(step): one = either(one, a[j::step])
        out = bytes(n)
        for i in range(8): out = either(out, (one[i:] + bytes(i)).translate(bytes(1) + bytes([1 << i]) * 255))
        return out
    has, glass = flags(bytes(bits)), flags(seen)
    if clouds:
        sky = mapfog.layers(clouds, W, rows, SlabLeft, SlabTop)
    W2 = W // 2
    def row(k, y):
        a, b = y * W2 + k * 24, y * cols + k * 2; c = b * 6
        out = colors[a:a + 88] + bits[c:c + 43] + bytes(2) + bits[c + 45:c + 46] + has[b:b + 1] + glass[b:b + 1]
        if not clouds: return out + bytes(RowBytes - 136)
        return out + (sky[a - 8:a + 88] if k else bytes(8) + sky[a:a + 88])   # from 16 pixels left of the slab on
    return b''.join(row(k, y) for k in range(count) for y in range(rows)), rows

RowBytes, Group, ListBytes, MaxPart = 136 + 96, 16, 128, 162   # MaxPart: the longest a row can get, partComes in MapDraw.h knows it too
def packPixels(v, known={}):   # 8 pixels, as RowUnpack.h reads them
    if (q := known.get(v)) is None:
        n = [v >> 4 * j & 15 for j in range(8)]; low, high = min(n), max(n)
        if len({*n}) > 2: q = bytes([15]) + v.to_bytes(4, 'little')
        else: q = bytes([high << 4 | low]) + (bytes([sum((c == high) << j // 2 + j % 2 * 4 for j, c in enumerate(n))]) if low < high else b'')
        known[v] = q
    return q
def packRow(row, known={}):
    """A row as the card has it, up to 2 parts, no part goes on in the next block: the map (RowUnpack.h says how it lies there), then its clouds where there are any, from a whole word on.
    Clouds: a word with 2 bits for each 8 numbers, the first ones highest: 0 none there, 3 half a word, all 8 are there with 2 bits each, 2 a word with 4 bits each, a half may be left over. In its low 8 bits the words of the part."""
    if (out := known.get(row)) is None:
        parts = []; last = bits = 0; body = b''
        if any(row[136:]):
            head = 0; b = b''
            for i in range(136, RowBytes, 8):
                e = row[i:i + 8]; head <<= 2; e = [e[j >> 1 | (j & 1) << 2] for j in range(8)]   # in the order of the word: the first 4 in the even places
                if not any(e): continue
                if all(e): head |= 3; b += struct.pack('<H', sum((v >> 2) << (j // 2 * 8 % 16 + j // 4 * 2 + j % 2 * 4) for j, v in enumerate(e)))   # 1, 6, 9, 14: 0 to 3
                else: head |= 2; b += struct.pack('<I', sum(v << 4 * j for j, v in enumerate(e)))
            b += bytes(-len(b) % 4); parts.append(struct.pack('<I', head << 8 | 1 + len(b) // 4) + b)
        for v in struct.unpack_from('<22I', row):
            bits = bits << 1 | (v != last)
            if v != last: body += packPixels(v); last = v
        has, glass = row[134:136]; bits = bits << 2 | any((has, glass)) << 1 | len(parts)
        if has | glass:
            last = more = 0; b = b''
            for i in range(22):
                if (has | glass) >> i // 3 & 1 and (v := row[88 + i // 3 * 6 + i % 3::3][:2]) != (last or bytes(2)): b += v; last = v; more |= 1 << i
            body += bytes([has, glass]) + more.to_bytes(3, 'little') + b
        out = known[row] = [bits.to_bytes(3, 'little') + body] + parts
    return out
def unpackRow(b, at):   # the check, as unpackRow and rowClouds in MapDraw.h -> the row as slabs made it, where it ends
    begin = lambda at: at if at % 512 and at % 512 + b[at & -512] < 512 else -(-at // 512) * 512 + 1
    at = begin(at); f = int.from_bytes(b[at:at + 3], 'little'); at += 3; v = 0; out = bytearray(136); sky = []
    for i in range(22):
        if f >> 23 - i & 1:
            low, high = b[at] & 15, b[at] >> 4; at += 1; v = low * 0x11111111
            if low > high: v = int.from_bytes(b[at:at + 4], 'little'); at += 4
            elif low < high: v += sum((high - low) << 4 * j for j in range(8) if b[at] >> j // 2 + j % 2 * 4 & 1); at += 1
        struct.pack_into('<I', out, i * 4, v)
    if f & 2:
        out[134:136] = b[at:at + 2]; more = int.from_bytes(b[at + 2:at + 5], 'little'); at += 5; v = bytes(2)
        for i in range(22):
            if (out[134] | out[135]) >> i // 3 & 1:
                if more >> i & 1: v = b[at:at + 2]; at += 2
                j = 88 + i // 3 * 6 + i % 3; out[j] = v[0]; out[j + 3] = v[1]
    if f & 1:
        at = begin(at) + 3 & ~3; bits, = struct.unpack_from('<I', b, at); end = at + (bits & 255) * 4; at += 4
        for i in range(12):
            c = bits >> 30 - 2 * i & 3; v = 0
            if c == 3: v, = struct.unpack_from('<H', b, at); at += 2; v = (v | v << 14) & 0x33333333; v = (v << 2) + (v & 0x11111111) + 0x11111111
            elif c: v, = struct.unpack_from('<I', b, at); at += 4
            e = [v >> 4 * j & 15 for j in range(8)]; sky += e[::2] + e[1::2]
        at = (at + 3) & ~3; assert at == end
    return bytes(out) + bytes(sky).ljust(96, b'\0'), at
def mapStrip(steps, rows):
    """A map picture on the card. steps: its slabs (`rows` rows each) for each step of its clouds, one without clouds. -> the packed rows, and for each slab and each step of it
    a list of ListBytes: where the picture begins (4 bytes, filled in at the end) and where every 16th row lies from there on, all in bytes.
    The first byte of each block says how many at its end are not used."""
    size = rows * RowBytes; out, lists = bytearray(), []; groups = -(-rows // Group); assert groups <= 62, 'a map with too many rows'
    def put(p, a, b):   # groups a to b of a slab -> where each lies
        at = []
        for y in range(a * Group, min(b * Group, rows)):
            for i, q in enumerate(packRow(bytes(p[y * RowBytes:(y + 1) * RowBytes]))):
                assert len(q) <= MaxPart, f'a row is longer than partComes waits for: {len(q)}'
                gap = -len(out) % 4 if i else 0; used = len(out) % 512
                if not used or used + gap + len(q) > 512:
                    if used: out[len(out) & -512] = 512 - used; out.extend(bytes(512 - used))
                    out.extend(bytes(4 if i else 1))
                else: out.extend(bytes(gap))
                if not i and not y % Group: at.append(len(out))
                out.extend(q)
        for g, q in enumerate(at):   # the check, as the game reads it
            for y in range((a + g) * Group, min((a + g + 1) * Group, rows)):
                got, q = unpackRow(out, q); assert got == p[y * RowBytes:(y + 1) * RowBytes], 'a row is not what it was'
        return at
    for s in range(len(steps[0]) // size):
        P = [p[s * size:(s + 1) * size] for p in steps]; still = put(P[0], 0, groups)
        done = {P[0]: still}   # the overworld's clouds stand still for some steps
        for p in P:
            if p not in done: done[p] = put(p, 0, groups)
            at = done[p]; base = at[0]
            lists.append(struct.pack(f'<I{groups}H', base, *(v - base for v in at)).ljust(ListBytes, b'\0'))
    return bytes(out), b''.join(lists)

Clear = 3   # what see-through is in the pictures below: no unit, mark or cursor has this number
def packed(rows, x0=0, y0=0):
    """A small picture over the map (rowThings in MapDraw.h): rows, y, x (int8), then for each row a byte, the first pair of pixels * 16 + how many pairs,
    and the pairs, the left pixel low, all turned by Clear so that see-through is 0."""
    ys = [y for y, r in enumerate(rows) if any(v is not None for v in r)]
    if not ys: return bytes(3)
    out = bytearray([ys[-1] - ys[0] + 1, (y0 + ys[0]) & 255, x0 & 255])
    for r in rows[ys[0]:ys[-1] + 1]:
        xs = [x for x, v in enumerate(r) if v is not None]
        if not xs: out.append(0); continue
        a, b = xs[0] // 2, xs[-1] // 2
        q = (r + [None])[a * 2:b * 2 + 2]
        assert a < 16 and b - a < 15 and Clear not in q, 'a picture over the map is too wide or has the color 3'
        out.append(a << 4 | b - a + 1)
        q = [Clear if v is None else v for v in q]
        out += bytes((q[i] | q[i + 1] << 4) ^ Clear * 17 for i in range(0, len(q), 2))
    return bytes(out)
def together(pics):   # where each one and the end of the last lies, 2 bytes each, then all of them
    at, out = 2 * len(pics) + 2, b''
    for p in pics: out += struct.pack('<H', at); at += len(p)
    return out + struct.pack('<H', at) + b''.join(pics)

def mapArt(mapsDir):   # the terrain's gray sheet and pictures, the buildings'
    gray, sheet = mapconv.loadSheet(mapsDir)
    S = mapconv
    colored = color.cells(color.art('tiles.png'), 48, 64)
    slots = [*range(S.TerrainTiles), *S.ExtraSlots]; assert len(gray) == len(slots)
    terrain = [colored[15 if i in S.Cracks else i].crop((0, 16, 48, 64)) for i in slots]
    terrain += [colored[i].crop((0, 16, 48, 64)) for i in (*S.HillArt, *S.WallArms)]   # after the tiles: bake() lays them on the plains and their ground textures
    sheet = [colored[i] for i in (*range(S.TerrainTiles, S.TerrainTiles + 10), *S.NewHQSlots)]
    buildings = sheet[:S.SheetHQ2] + [sheet[S.SheetLab], sheet[S.SheetHQ2], ImageOps.mirror(sheet[4])] + [colored[i] for i in S.CitySlots]
    return gray, terrain, buildings + [Image.new('RGBA', (48, 64))] * (S.NewHQ1 - len(buildings)) + sheet[-2:]

def texts():   # loca.txt: (name or None, text)
    out = []
    for line in open(os.path.join(ROOT, 'ArduwarsFX/fxdata/loca.txt')):
        line = line.split("'")
        if len(line) == 3 and 'string' in line[0] and not line[0].startswith('//'):
            out.append((line[0].split('=')[0].strip() if '=' in line[0] else None, ''.join(n.ljust(12, '\0') for n in line[1].split('|')) if '|' in line[1] else boxfont.text(line[1])))
    return out

def runJob(f): return job(f)

def chipProgram(*source):   # a program for the chip that lies on the card. Linked for two places it has to be the same: then it runs anywhere
    gcc = sorted(glob.glob(os.path.expanduser('~/Library/Arduino15/packages/CHGame/tools/riscv-none-embed-gcc/*/bin/riscv-none-embed-gcc')))[-1]; out = []
    with tempfile.TemporaryDirectory() as d:
        for at in '0', '0x20004800':
            subprocess.run([gcc, '-march=rv32imacxw', '-mabi=ilp32', '-Os', '-ffreestanding', '-nostdlib', '-Wl,--no-relax,-e0,-Ttext=' + at, *source, '-o', d + '/a'], check=True)
            subprocess.run([gcc[:-3] + 'objcopy', '-O', 'binary', '-j', '.text', d + '/a', d + '/a.bin'], check=True); out.append(open(d + '/a.bin', 'rb').read())
    b = out[0]; assert b == out[1], 'a program on the card has to run anywhere'
    assert len(b) <= 512, 'a program on the card has to fit into a block'; return b
def rowclouds(): return chipProgram(os.path.join(HERE, 'rowclouds.S')).ljust(512, b'\0')

def main(names):
    head = ['// Made by tools/dxcard.py. Do not edit. The places of everything in AWDATA.BIN on the SD card.', '#pragma once', '#include <stdint.h>']
    const = lambda name, v: head.append(f'constexpr uint32_t {name} = {v};')
    gray, terrain, buildings = mapArt(MAPS)

    # ---- the pieces ----
    lines = []
    frames = lambda f, w, h: color.cells(color.art(f), w, h)
    # ---- the story's pictures: a fixed room of pieces each, how many follow in the piece's unused nibble ----
    A = lambda f: Image.open(os.path.join(ART, 'story', f)).convert('RGBA')
    def cells(name, sheet, boxes, s='Story', done=False):   # s: the screen whose colors they are in, done: it already has them
        ps = [(fewest if name == 'Face' else pieces)(indexes(sheet.crop(b) if done else color.paintIn(s, sheet.crop(b), color.Paper) if s == 'Story' else color.paint(sheet.crop(b), color.Paper), s)) for b in boxes]
        room = max(map(len, ps)); assert room <= 16
        const(name + 'Pieces', len(lines)); const(name + 'Room', room)
        for p in ps:
            for i in range(room): lines.append(p[i][:4] + bytes([p[i][4] | len(p) - 1 - i]) + p[i][5:] if i < len(p) else bytes(8))
        print(f'{name}: {len(ps)} pictures of {room} pieces')
    grid = lambda s, w, h: [(x, y, x + w, y + h) for y in range(0, s.height, h) for x in range(0, s.width, w)]
    C = lambda f: Image.open(os.path.join(ROOT, 'Assets/GamespritesColor/story', f)).convert('RGBA')
    for name, f, w in (('Face', 'portraits_56x80.png', (56, 80)), ('Flag', 'storyFlag_32x32.png', (32, 32))): cells(name, C(f), grid(C(f), *w), done=True)
    def looks(name, sheet):   # pictures as rows of color numbers, every one in as many pieces as the biggest
        ps = [pieces([r[:] for r in rows]) for rows in sheet]; room = max(map(len, ps)); const(name + 'Pieces', len(lines)); const(name + 'Room', room)
        for p in ps: lines.extend(p[i][:4] + bytes([p[i][4] | len(p) - 1 - i]) + p[i][5:] if i < len(p) else bytes(8) for i in range(room))
    menu, menuData = menupics.load(); medal = medals.Menu(menu, menuData); menuData = medal.data
    looks('Badge', medals.bigs()); looks('FlagMedal', medals.flags()); looks('Medal', medal.smalls)   # the story's medals: Easy, Normal, Hard big and small on the continent, and small in the main menu for each entry's colors
    const('FlagFrames', C('storyFlag_32x32.png').width // 32)
    screens.sprites(cells, color, ART, head, dict(texts()))   # battle, menus, dust
    cells('Cursor', color.art('cursor_48x24.png'), [(0, 0, 48, 24)], 'Map', True)   # the overworld's

    # ---- the maps: records and strips ----
    files = [f for f in mapconv.mapFiles(MAPS) if not f.startswith('Story/') and mapconv.mapName(f) in names]
    if len(files) != len(names): sys.exit(f'not all of {names} are maps')
    data = bytearray(1)   # address 0 is no address
    listLines, text = mapconv.mapLines(MAPS, files)   # the menu's two lists, with their categories
    files += [f for f in mapconv.mapFiles(MAPS) if f.startswith('Story/')]   # the story's maps last, not in the list
    goals = [mapconv.mapGoal(os.path.join(MAPS, f)) for f in files]
    for _, line in goals:
        if line and line not in text: text.append(line)
    number = lambda i: 1 + sum(len(t) + 1 for t in text[:i])
    colored = color.cells(color.art('tiles.png'), 48, 64)
    pics, records = {k: colored[k] for k in mapconv.SceneryNames}, []
    bridges = [colored[i] for i in (mapconv.TerrainTiles + mapconv.SheetBridge, mapconv.TerrainTiles + mapconv.SheetBridge + 1, *mapconv.LandBridge, *mapconv.BridgeJoints)]
    strip, routeData = bytearray(), bytearray()
    crackIds = [mapconv.ExtraId[i] for i in mapconv.Cracks]; looseIds = (*crackIds, *(mapconv.ExtraId[i] for i in mapconv.Rubble))
    def draw(at):   # the slow part of a map: its picture, with fog over it one for each step of the way
        f, step = at; path = os.path.join(MAPS, f)
        w, h, tiles, blds, decks = mapconv.loadMap(path, gray, buildings)
        scenery, shifted = mapconv.loadScenery(path, w, h, tiles, decks)
        parts = mapconv.shiftedParts(shifted, w, h, tiles, decks, pics)
        under, over, custom = mapconv.loadCustom(path, h, lambda im: im.convert('RGBA'))
        custom = {k: color.custom(k[1], im) for k, im in custom.items()}
        scenery = sorted(scenery + under, key=lambda p: p[3])
        # ponytail: one still picture of the sea (wave step 0). The glints need the other 15 on the card and reads to show them.
        depth = Image.new('L', (((w + h) * 24 + 48 + 63) // 64 * 64, ((w + h) * 12 + 48 + 63) // 64 * 64))
        pic, _, _ = mapconv.bake(w, h, tiles, blds, terrain, buildings, decks, bridges, scenery, {**pics, **custom}, over, parts, depth, mapconv.hillColors(path))
        grid = [mapconv.terrainKind(t) for t in tiles]
        for c, r, d in decks: grid[r * w + c] = mapconv.Road | mapconv.Bridge
        shown = pic.copy() if any(t in crackIds for t in tiles) else pic   # the picker shows the cracked walls whole
        for i, t in enumerate(tiles):
            if t in crackIds: shown.alpha_composite(colored[mapconv.CrackArt[crackIds.index(t)]], ((i % w - i // w + h - 1) * 24, (i % w + i // w) * 12 - 16) if i else (0, 0))
        return w, h, tiles, blds, grid, None if step or f.startswith('Story/') else pickmaps.sizes(shown), slabs(pic, depth, w, h, clouds=mapfog.load(path, h))
    global job
    job = draw
    with multiprocessing.get_context('fork').Pool() as pool: done = iter(pool.map(runJob, [(f, 0) for f in files], 1))   # all maps side by side
    drawn = [[next(done)] for f in files]
    pickPics = [copies[0][5] for copies in drawn]   # each map once more in the picker's sizes
    job = lambda copies: mapStrip([c[-1][0] for c in copies], copies[0][-1][1])
    with multiprocessing.get_context('fork').Pool() as pool: packs = pool.map(runJob, drawn, 1)
    lists = bytearray()   # of all maps, then the overworld
    def place(picture, its):   # a packed picture goes on the card -> its first list, in windows of 128 bytes
        at = len(lists) // ListBytes; strip.extend(bytes(-len(strip) % 512))
        for i in range(0, len(its), ListBytes): lists.extend((int.from_bytes(its[i:i + 4], 'little') + len(strip)).to_bytes(4, 'little') + its[i + 4:i + ListBytes])
        strip.extend(picture); return at
    for f, (goal, line), copies, (picture, its) in zip(files, goals, drawn, packs):
        path = os.path.join(MAPS, f); w, h, tiles, blds, grid, *_ = copies[0]
        blds.sort(key=lambda b: (b[0] + b[1], b[4]))
        money, units, late = mapconv.startSetup(path, w, h, tiles, blds)
        start = bytearray(mapconv.startData(w, h, grid, blds, mapconv.unitStarts(path), (money, units)))
        for i in (128 + 4 + 4, 128 + 4 + 6):   # the views' y: this screen is 64 rows higher, its middle 32 lower
            start[i:i + 2] = ((int.from_bytes(start[i:i + 2], 'little') - 32) & 0xFFFF).to_bytes(2, 'little')
        at = number(text.index(line)) if line else 0
        def unit(u): a, b, k, hp = u; return bytes([a & 31, b & 31, k, hp, b >> 6, a >> 5 & 1, a >> 6 & 1, a >> 7 | (b >> 5 & 1) << 1])   # AWUnit (Match.h)
        end = 142 + 2 * mapconv.MaxUnits * 4   # mapconv packs a unit in 4 bytes, and its tall tiles (the first 128) are not needed: the grid says it
        start = bytes(start[128:142]) + b''.join(unit(start[i:i + 4]) for i in range(142, end, 4)) + bytes(start[end:])
        late = bytes(late[:1]) + b''.join(bytes(late[i:i + 2]) + unit(late[i + 2:i + 6]) for i in range(1, len(late), 6))
        ram = bytes(g | 32 * (t in looseIds) for g, t in zip(grid, tiles))   # 32: a cracked or destroyed wall
        cracks = [bytes([i % w, i // w | crackIds.index(t) << 7]) for i, t in enumerate(tiles) if t in crackIds]
        if len(cracks) > mapconv.MaxCracks: sys.exit(f'{f}: {len(cracks)} cracked walls, {mapconv.MaxCracks} at most')
        for c, r, k, o, px, py, m in blds:   # AWBld (MapView.h)
            ram += bytes([c, r, k | mapconv.picture(k, o, m) << 4])
        ram += late + b''.join(cracks)   # crackAt (MapView.h) finds them from the end
        sb = place(picture, its)
        routeAt = len(routeData)
        kinds = mapconv.kindsFor(w, [g & 7 for g in grid], blds)
        for i, t in enumerate(tiles):
            if t in crackIds: kinds[i] = mapconv.Crack
        routeData += mapconv.routes(w, h, kinds, blds) + mapconv.crackRoutes(w, h, kinds)
        records.append(struct.pack('<4B2IHBx', w, h, len(blds), bool(mapfog.objects(path)), sb, routeAt, len(ram), len(cracks))   # AWMapHeader
                       + bytes(start) + goal + bytes([at & 255, at >> 8]) + ram)
        print(f'{f}: {w}x{h}, {len(blds)} buildings, {len(ram)} bytes in RAM, {len(picture) >> 10} KB')
    # ---- what lies over the map: every unit in 16 pictures (the front, then the back, 8 steps each), a block each, its last 2 bytes say how long it is. Then the small things and the arrow ----
    strip += bytes(-len(strip) % 512)
    const('LookBlocks', len(strip) // 512)
    for side in range(2):
        for kind in range(Kinds):
            for col in range(16):
                b = packed([[None] * 3 + r + [None] * 3 for r in unitRows(side, kind, col)], -4, -1)   # from an even column on
                assert len(b) <= 510; strip += b.ljust(510, b'\0') + struct.pack('<H', len(b))
    halves = lambda im: [packed([r[x:x + 24] for r in indexes(im)], x) for x in range(0, im.width, 24)]
    ring = indexes(color.art('cursor_48x24.png'))
    small = halves(color.art('cursor_48x24.png')) + [packed([[None] * (i < 3) + r for r in indexes(im)]) for i, im in enumerate(frames('marks_16x16.png', 16, 16) + frames('sandbags_24x8.png', 24, 8))]   # the flags and the star stand on odd columns
    for n in range(1, 10):   # the health badge of a hurt unit: a black box of 6x8, white inside, the digit in black
        rows = [[0 if not x or not y else 9 for x in range(6)] for y in range(8)]
        for y, bits in enumerate(boxfont.Data[(223 + n) * 16 + 1:(223 + n) * 16 + 10]):
            for x in range(8):
                if bits >> x & 1: rows[y + 2][x + 2] = 0
        small.append(packed(rows))
    for i, b in enumerate(buildings):   # the cursor on a building's tile, for each building: it hides some of the back
        hides = lambda x, y: y < 12 and b.getpixel((x, y + 32))[3] >= 128 and not (i == 3 and x >= 32 and y >= 4)   # the airport's runway lies flat
        small += [packed([[None if hides(x + j, y) else ring[y][x + j] for j in range(24)] for y in range(24)], x) for x in (0, 24)]
    const('SmallCrack', len(small))   # a cracked wall along the columns, along the rows. Each in the light, then in the fog, and that in four: the wall, its last 6 columns that lie over the wall in front, the left and the right half of what is left of it
    inFog = lambda rows: [[v if v is None else 0 if (x // 4 ^ y) & 1 else v & 7 for x, v in enumerate(r)] for y, r in enumerate(rows)]
    for way, (i, gone) in enumerate(zip(mapconv.CrackArt, mapconv.Rubble)):
        lawn = indexes(colored[15]); bits = [[v if v != g else None for v, g in zip(r, l)] for r, l in zip(indexes(colored[gone]), lawn)]
        for fog in (0, 1):
            rows, left = [inFog(q) if fog else q for q in (indexes(colored[i]), bits)]
            for x0, x1 in (((8, 33), (32, 39)), ((14, 40), (8, 15)))[way]:
                own = lambda x: x <= 32 if way == 0 else x >= 15
                a = x0 & ~1; small.append(packed([[r[x] if own(x) == ((x0, x1) in ((8, 33), (14, 40))) else None for x in range(a, x1)] for r in rows], a, -16))
            small += [packed([r[x:x + 24] for r in left], x, -16) for x in (0, 24)]
    const('SmallBlast', len(small))   # a wall that is shot (breakWall in Turn.h): the battle's burst, fireball, smoke and thin smoke in the map's colors, 48 wide in halves, then 3 stones
    def onMap(im, thin=False):   # orange: yellow and brown in turn. No red, that is the enemy leader's color
        to = {color.rgb(color.Sets['Battle'][k]): v for k, v in {0: 0, 1: 9, 2: 1, 3: 8, 4: 1, 5: 4, 6: 4, 8: 8, 9: 9, 10: 12, 11: 4}.items()}; fire = color.rgb(color.Sets['Battle'][7]); p = im.convert('RGBA').load()
        return [[None if p[x, y][3] < 128 or thin and (x + y) & 1 else (12 if (x + y) & 1 else 4) if p[x, y][:3] == fire else to[p[x, y][:3]] for x in range(im.width)] for y in range(im.height)]
    burst = Image.new('RGBA', (48, 48)); burst.paste(screens.battle('fx', color).crop((96, 0, 128, 32)), (8, 8)); booms = screens.battle('boom', color); ball, smoke = booms.crop((48, 0, 96, 48)), booms.crop((0, 0, 48, 48))
    for rows in onMap(burst), onMap(ball), onMap(smoke), onMap(smoke, True): small += [packed([r[x:x + 24] for r in rows], x) for x in (0, 24)]
    small += [packed(rows) for rows in ([[None, 0, 0, 0, 0, None], [0, 9, 9, 9, 1, 0], [0, 9, 1, 1, 8, 0], [0, 1, 1, 8, 8, 0], [None, 0, 0, 0, 0, None]], [[None, 0, 0, 0, None], [0, 9, 9, 1, 0], [0, 1, 8, 8, 0], [None, 0, 0, 0, None]], [[0, 0, 0, None], [0, 9, 1, 0], [0, 1, 8, 0], [None, 0, 0, 0]])]
    assert len(small) < 128, 'SmallTag in Device.h'
    small = together(small); const('SmallBlocks', len(strip) // 512); strip += small + bytes(-len(small) % 512)
    arrows = color.art('arrow_48x24.png'); arrow = together(sum((halves(arrowart.slot(arrows, i)) for i in arrowart.SLOTS), []))
    const('ArrowBlocks', len(strip) // 512); const('ArrowParts', 2 * len(arrowart.SLOTS)); strip += arrow + bytes(-len(arrow) % 512)
    at = struct.unpack_from(f'<{2 * len(arrowart.SLOTS) + 1}H', arrow); size = [at[i + 2] - at[i] for i in range(0, len(at) - 1, 2)]   # of each tile: 4 starts, 2 straights, 4 corners, 4 heads
    const('ArrowRoom', 4 * len(arrowart.SLOTS) + max(size[:4]) + sum(size[4:10]) + max(size[10:]))   # the most a path needs (arrowPack in Rules.h)
    print(f'over the map: small things {len(small)} bytes, the arrow {len(arrow)}')

    # the overworld, as slabs too (768x384, nothing on it stands up). Once without the clouds over the last missions, then for each of the 24 places the clouds drift through (cloudCopy in Story.h)
    land = [r + [0] * 24 for r in indexes(C('continentIso_128x128.png').crop((0, 0, 768, 384)), 'Story')]
    clouds = [indexes(f, 'Story') for f in color.cells(C('continentFog_72x72.png'), 72, 72)[:3]]
    above = [bytes(RowBytes)] * SlabTop; land = [r + [0] * 8 for r in land]
    slab = lambda px, k: b''.join(above + [bytes(a | b << 4 for a, b in zip(r[k * 48:k * 48 + 176:2], r[k * 48 + 1:k * 48 + 176:2])).ljust(RowBytes, b'\0') for r in px])
    copies = [land]
    for t in [n * 32 + m for n in range(8) for m in (0, 11, 22)]:
        px = [r[:] for r in land]
        for i, (x0, y0) in enumerate(Clouds):
            n = (t + i % 3 * 85 & 255) >> 5; x0 += 7 - n if n & 4 else n
            for y, r in enumerate(clouds[i % 3]):
                for x, v in enumerate(r):
                    if v is not None: px[y0 + y][x0 + x] = v
        copies.append(px)
    const('ContinentLists', place(*mapStrip([b''.join(slab(px, k) for k in range(14)) for px in copies], 384 + SlabTop))); strip += bytes(-len(strip) % 512)
    src = features.script(open(os.path.join(ROOT, 'Assets/Story/story.txt')).read()).replace('ARDUWARS FX', 'ARDUWARS DX')   # the FX game's script, with this game's name
    end = C('endCard_128x128.png'); assert end.size == (128, 128), 'the end picture is one screen'
    cast, _, credits, _ = story.parse(src)
    roll = rollStrip(story.sceneBytes(credits, cast), indexes(C('rollPanels_128x92.png'), 'Roll'), indexes(C('rollBoxes_128x120.png'), 'Roll'), indexes(C('rollTextures_128x170.png'), 'Roll'), indexes(end, 'Roll'))   # its rows and its windows
    loop = indexes(C('endLoop_128x48.png'), 'Roll'); assert loop[:48] == indexes(end, 'Roll')[54:102], 'endLoop_128x48.png does not start with the end picture'
    film = rollFilm(*roll, indexes(C('rollArt_128x102.png'), 'Roll'), loop)
    const('RollFilm', len(strip) // 512); const('RollLast', len(film) // 8192 - 1); strip += film   # 16 blocks for each row the roll moves
    const('EndLoop', len(strip) // 512); const('EndSteps', len(loop) // 48); strip += screens.screen(Image.frombytes('L', (128, len(loop)), bytes(sum(loop, [])))); const('CloudProgram', len(strip) // 512); strip += rowclouds()   # the end picture's rows that move, 6 blocks a step
    const('HackStrip', len(strip) // 512); strip += screens.hack(color, C, dict(texts()))
    strip += screens.strips(len(strip) // 512, const, color, ART)
    menuData = pickmaps.data(menu, menuData, [pickPics[m] for m in listLines[0][1] if m != 255]); menuData, answers = menupics.own(menu, menuData); menuAt = len(strip) // 512; strip += menuData + bytes(menupics.IndexBlocks * 512)   # the last blocks: a text's place among the pictures, below
    chars, charData = charpics.load(); charData = charpics.own(chars, charData); charAt = len(strip) // 512; strip += charData
    const('PromptStamp', len(strip) // 512 - menuAt - menu['bake']); strip += prompts.data(dict(texts()))   # from BakeBlock on, as the menus' pictures
    const('HeadStamp', len(strip) // 512 - menuAt - menu['bake']); strip += shophead.data(dict(texts()))   # the shop's name and the group of units
    const('BarFilm', len(strip) // 512 - menuAt - menu['bake']); strip += prompts.bars(story.parse(features.script(open(os.path.join(ROOT, 'Assets/Story/story.txt')).read()))[1])
    talks = talk.data([struct.unpack_from('<16H', charData, i * 32) for i in range(9)])   # what the leaders say in a battle
    for name, d in zip(('TalkFilm', 'TalkFace'), talks): const(name, len(strip) // 512 - menuAt - menu['bake']); strip += d
    # The orders' strips once more, in the order of the orders (Turn.h, OLoad to OReturn): for each army the 9 with the usual words, then the 9
    # with smaller words. Orders.h works their places out. SIGNAL's four come from the characters' pictures, the others from the menus'.
    bake = menuAt + menu['bake']; num = menu['numbers']; L = 194   # LabelSize in Strips.h
    labelAt = lambda n: bytes(strip[(bake + n) * 512:(bake + n + L) * 512])
    # Entries of the match menu that do nothing (user, 2026-12-27): all but the black turns gray, color 1 on the map and with every character
    gray = bytes((v & 15 if v & 15 in (0, 13) else 1) | (v >> 4 if v >> 4 in (0, 13) else 1) << 4 for v in range(256))
    const('MenuAnswers', len(strip) // 512 - bake); strip += answers   # NO and YES over the main menu
    const('LockedLabel', len(strip) // 512 - bake)   # ULTIMATE without the full bar, army 1 and 2
    for a in (0, 1): strip += labelAt(charAt - bake + chars['at']['SkillLabel'] + a * L).translate(gray)
    # "0 left" for the match menu: "8 left" with an open middle. It goes where "N left" with N = 0 points, "Quit to menu" in the armies' looks, which only the story shows
    for side in (0, 1):
        n = menu['texts']['LOCA_unitsLeft'] + num['LabelStamp'] + side * num['LabelLook']; zero = bytearray(labelAt(n + 8 * L))
        zero[6 * 48 + 11:6 * 48 + 13] = zero[5 * 48 + 11:5 * 48 + 13]   # the resting strip, 10 rows of 48 bytes a block
        for t in range(2, L, 3): row = (t + 1) * 512 + 9; zero[row + 48:row + 51] = zero[row:row + 3]   # the 64 of the chosen one: row 11 as row 10
        strip[(bake + n) * 512:(bake + n + L) * 512] = zero.translate(gray)
    # "Undo turn" for the match menu, only player 1 has it (spikes/undo/bake.py of the workspace). It goes where "Start mission" stands in the armies' looks, which only the story shows: the strip in army 1's, the question in army 2's
    n = menu['texts']['LOCA_start'] + num['LabelStamp']; undo = lzma.decompress(open(os.path.join(ROOT, 'tools/standin/undo.xz'), 'rb').read()); menu['texts']['LOCA_undoAsk'] = n + num['LabelLook']
    for to, part in ((n, undo[:L * 512]), (n + num['LabelLook'], undo[L * 512:])): strip[(bake + to) * 512:(bake + to) * 512 + len(part)] = part
    usual = [menu['texts'].get('LOCA_' + n, 0) for n in 'load attack capture unload fortify skipTurn moveOrder'.split()] + [None, menu['texts']['LOCA_return']]
    const('OrderLabel', len(strip) // 512 - bake)
    for a in (0, 1):
        for tight in (0, 1):
            for o in range(9):
                if o == 7: strip += labelAt(charAt - bake + chars['at']['SignalLabel'] + (tight * 2 + a) * L)
                else: strip += labelAt(num['LabelStamp'] + a * num['LabelLook'] + (num['TightLabel'] + (o - (o == 8)) * L if tight else usual[o]))
    for name, n in menu['strips'].items(): const(name, menuAt + n)
    for name, n in menu['numbers'].items(): const(name, n)
    pieceBlocks = (len(lines) + 1) // 2
    const('mapList', len(data))
    data += bytes([len(names)])   # the list ends before the story's maps
    at = len(data) + 3 * len(records)
    for r in records: data += at.to_bytes(3, 'big'); at += len(r)
    recordAt = []
    for r in records: recordAt.append(len(data)); data += r
    const('mapLists', len(data)); at = 0
    for run, rows in listLines: data += bytes([at, len(rows)]) + number(run).to_bytes(2, 'little'); at += len(rows)
    const('mapLines', len(data)); data += bytes(m for _, rows in listLines for m in rows)
    data += bytes(-len(data) % 512)   # 32 glyphs in one read: signs and digits, capitals, small letters
    const('boxFont', len(data)); data += boxfont.Data
    pick = [m for m in listLines[0][1] if m != 255]; assert listLines[0][1] == listLines[1][1], 'one dial for both lists: every map must be in both'
    firsts = [i - listLines[0][1][:i].count(255) for i, m in enumerate(listLines[0][1]) if m == 255]   # where each category starts on the dial
    const('PickCount', len(pick)); const('pickMaps', len(data))   # per place on the dial: the map, the first place of the category before and after
    jumps = [(firsts[c - 1], firsts[(c + 1) % len(firsts)]) for c in (sum(f <= i for f in firsts) - 1 for i in range(len(pick)))]
    for m, j in zip(pick, jumps): data += bytes([m, *j])
    const('SlideStrip', len(strip) // 512); strip += pickslide.data(menu, menuData, jumps)   # the slide to each of them
    const('mapText', len(data))
    lineOf = {l for _, l in goals}
    for t in text: data += (boxfont.say if t in lineOf else boxfont.title)(t).encode() + b'\0'
    data += bytes(-len(data) % 32)   # 32 bytes each: one lies in one read
    const('palettes', len(data))
    for s in color.OnCard.values(): data += b''.join(color.c565(v).to_bytes(2, 'little') for v in s)
    for name, t in texts():
        if name: const(name, len(data))
        data += t.encode('latin-1') + b'\0'

    cast, blob, rec, credit, lostAt = story.build(src, MAPS)
    rec = bytearray(rec)
    everyMap = mapconv.mapFiles(MAPS)
    wide = rec[:2]
    for m in range(rec[0]):   # 18 bytes a mission (Match.h): the map's number on this card, and in the place of the FX game's camera this continent's part with the spot in it, 2 numbers of 16 bits (story.camX, camY)
        r = rec[2 + m * 16:18 + m * 16]
        wide += bytes([files.index(everyMap[r[0]])]) + r[1:7] + struct.pack('<2H', min(max(r[5] * 3 - 64, 0), 640) // 2, min(max(r[6] * 3 // 2 - 60, 0), 256) & ~1) + r[9:]
    rec = wide
    for name, at in (('storyText', 0), ('storyScenes', credit), ('storyLost', lostAt)): const(name, len(data) + at)
    base = int(next(l for l in head if ' mapText = ' in l).split()[-1][:-1]) - 1   # TextBase in Turn.h
    place = {l.split()[2]: int(l.split()[-1][:-1]) - base for l in head if ' LOCA_' in l}
    lines2 = {t: number(i) for i, t in enumerate(text)}   # a map's own goal
    for name, n in menu['texts'].items(): i = menuAt + len(menuData) // 512; at = i * 512 + (place[name] if name in place else lines2[name]) * 2; strip[at:at + 2] = n.to_bytes(2, 'little')
    data += blob
    data += bytes(-(len(data) + 2 + 11) % 128)   # a read of the card's data brings 128 bytes: so none cuts a mission's camera and scenes, or its map and goal, in two (16 missions: the cuts are in front of a name, a BEFORE and an AFTER)
    const('storyMissions', len(data)); const('MissionCount', rec[0]); data += rec
    # the songs: first piece of 32 bytes, pieces, tempo. Then the scene theme of each mission
    tracks, scenes = songs.build()
    const('musicThemes', len(data)); notes = b''
    for _, score, tempo in tracks: data += (len(notes) // 32).to_bytes(2, 'little') + bytes([len(score) // 32]) + tempo.to_bytes(2, 'little'); notes += score
    const('missionThemes', len(data)); data += bytes(scenes)
    strip += bytes(-len(strip) % 512)
    # the colors by character, finished (leadSets): for newColors as ColorsChar, the map's own ones below in the data part
    pairSets, sets = leadSets([[color.c565(v) for v in s] for s in color.OnCard.values()], [list(struct.unpack_from('<16H', charData, i * 32)) for i in range(15)], chars['tints'])
    at = (len(strip) // 512 - menuAt) * 16
    for name, n in (('ColorsBand', 0), ('ColorsExplain', 900), ('ColorsPick', 1100), ('ColorsVs', 1109)): const(name, at + n)
    strip += b''.join(struct.pack('<16H', *s) for s in sets); assert len(sets) == 1209; strip += bytes(-len(strip) % 512)
    # the nets of the main menu, the options and the results (nets.py): the pictures they need once more in another order here, the nets in the data part below
    net, again, netNumbers = nets.build(menu, menuData, len(strip) // 512 - menuAt - menu['bake']); strip += again
    assert len(data) < 65536
    data += bytes(-len(data) % 512)
    const('pairColors', len(data)); data += b''.join(struct.pack('<16H', *s) for s in pairSets); data += bytes(-len(data) % 512)   # 96 bytes a pair: the map, the black screen, the battle
    const('MedalRows', len(data)); data += medal.rows + bytes(-len(medal.rows) % 512)   # where the small medal stands in the main menu's pictures
    const('Nets', len(data)); data += net.data(); assert len(data) < 1 << 22, 'the game reads the data part up to 4 MB'
    for name, n in netNumbers.items(): const(name, n)
    const('SoundBlock', len(data) // 512); data += effects()
    const('RouteData', len(data))
    routeStart = len(data)
    data += routeData + bytes(-len(routeData) % 512)
    listStart = len(data); data += lists + bytes(-len(lists) % 512); assert len(data) <= 0x7FFF * 128, 'the cache can not number so many windows (DataTag)'
    head[:] = [f'constexpr uint32_t ContinentLists = {int(l.split()[-1][:-1]) + listStart // ListBytes};' if ' ContinentLists = ' in l else l for l in head]
    # from RollFilm on every block is packed for itself, a list in the data part says where it begins (unpackBlock in Device.h)
    first = int(next(l for l in head if ' RollFilm = ' in l).split()[-1][:-1]); blocks = len(strip) // 512 - first
    with tempfile.TemporaryDirectory() as t:
        subprocess.run(['c++', '-O2', '-std=c++17', os.path.join(HERE, 'pack.cpp'), '-o', os.path.join(t, 'pack')], check=True)
        small = subprocess.run([os.path.join(t, 'pack')], input=bytes(strip[first * 512:]), stdout=subprocess.PIPE, check=True).stdout
    const('PackList', len(data) // 128); listed = len(data); data += bytes(blocks * 4); data += bytes(-len(data) % 512); assert len(data) <= 0x7FFF * 128, 'the cache can not number so many windows (DataTag)'
    base = (len(data) // 512 + pieceBlocks + first) * 512
    data[listed:listed + blocks * 4] = b''.join((base + v).to_bytes(4, 'little') for v in struct.unpack_from(f'<{blocks}I', small, len(small) - 4 - blocks * 4))
    strip[first * 512:] = small[:-4 - blocks * 4]
    const('PackFrom', len(data) // 512 + pieceBlocks + first)
    for i in range(listStart, listStart + len(lists), ListBytes): data[i:i + 4] = (int.from_bytes(data[i:i + 4], 'little') + (len(data) // 512 + pieceBlocks) * 512).to_bytes(4, 'little')
    const('PieceBlock', len(data) // 512)
    const('StripBlock', len(data) // 512 + pieceBlocks)
    for a in recordAt:   # the places on the card, now that they are known
        v = struct.unpack_from('<2I', data, a + 4); struct.pack_into('<2I', data, a + 4, v[0] + listStart // ListBytes, v[1] + routeStart)
    const('NewColors', (len(data) // 512 + pieceBlocks + menuAt) * 512); const('BakeBlock', len(data) // 512 + pieceBlocks + menuAt + menu['bake'])   # the menus' colors and pictures
    const('ColorsChar', (charAt - menuAt) * 16)   # the 9 leaders on the dark map, the picker and VS screen, the dark battle: what leadSets starts from
    for name, n in chars['at'].items(): const(name, charAt - menuAt - menu['bake'] + n)   # from BakeBlock on, as the menus' pictures
    const('LeadStrip', charAt + chars['at']['CharScreen'])   # the picker's screens, from StripBlock on
    const('SableGray', chars['tints'][6][1])   # Sable's boxes (boxColor)
    const('MusicBlock', len(data) // 512 + pieceBlocks + len(strip) // 512)
    out = bytes(data) + b''.join(p.ljust(256, b'\0') for p in lines).ljust(pieceBlocks * 512, b'\0') + bytes(strip) + notes.ljust(-(-len(notes) // 512) * 512, b'\0')
    const('RoomBlock', len(out) // 512)   # tools/board.py puts the parts of the program there
    if len(out) > 256 << 20: sys.exit(f'AWDATA.BIN would have {len(out) >> 20} MB, the simulator takes 256: less mapRoom')
    os.makedirs(os.path.join(GAME, 'sdcard'), exist_ok=True)
    open(os.path.join(GAME, 'sdcard/AWDATA.BIN'), 'wb').write(out)
    save = os.path.join(GAME, 'sdcard/AWSAVE.BIN')   # empty, the game writes into it. It belongs on the card next to AWDATA.BIN. One that is there stays
    if not os.path.exists(save): open(save, 'wb').write(bytes(1024))
    open(os.path.join(GAME, 'card.h'), 'w').write('\n'.join(head) + '\n')
    now = menupics.source(texts(), [mapconv.mapName(files[m]) for m in pick])
    old = [k for k in now if now[k] != menu['from'].get(k)] + [l for l in (goals[m][1] for m in pick) if l and l not in menu['texts']]
    if old: print('THE MENU PICTURES ARE OLD, run spikes/boxes/newcard.py of the workspace, then this again. Changed:', *old)
    print(f'card file: {len(out)} bytes: data {len(data)}, {len(lines)} pieces (biggest {max(map(len, lines))}), strips {len(strip)}')

def rollStrip(scene, panels, boxes, textures, end):
    """The front of the end credits, one picture 128 wide, and in it the panels as windows (None: rollFilm puts the drawings behind them): 124 black rows, the logo in the place of the first group of
    lines, then for each group its panel and a box in the black bar below it, in it its first line as a heading in bold gold letters and the others in white, then the end picture.
    scene: the roll's step (story.sceneBytes), panels: the sheet's rows of palette numbers in the colors of 'Roll' (None: see-through), a cell of
    92 rows for the logo and for each group, boxes: the same for the empty boxes, a cell of 120 rows for each group without the logo's, the heading starts
    at row 20 (spikes/credits-menu/boxes.py of the workspace makes them as wide as the names), textures: cells of 170 rows,
    they fill every second bar instead of black, from the first on (textures.py there), end: the end picture's rows."""
    Gold = (9, 9, 9, 8, 8, 7, 7, 6, 6)   # a color for each row of a heading
    rows = [[0] * 128 for _ in range(124)]
    def write(line, t, colors):   # a line in the middle of these 9 rows
        x = 64 - boxfont.width(t) // 2
        for c in t:
            g = boxfont.Data[ord(c) * 16:ord(c) * 16 + 10]
            for j in range(9):
                for i in range(8):
                    if g[1 + j] >> i & 1:
                        assert 0 < x + i < 127 and None not in line[j][x + i - 1:x + i + 2], f'the roll: {t!r} does not fit into its box, make rollBoxes_128x120.png again'
                        line[j][x + i] = colors[j]
            x += g[0]
    def gap(n): rows.extend([0] * 128 for _ in range(n))
    wins = []   # the rows of each panel
    bars = []   # the middle of each panel: from there to the next one the see-through dots are its bar's
    groups = scene[2:scene.index(0, 2)].decode().split('\n\n')
    assert len(panels) == 92 * len(groups), f'the credits have {len(groups)} groups, rollPanels_128x92.png has {len(panels) // 92} cells: one for each'
    assert len(boxes) == 120 * (len(groups) - 1), 'rollBoxes_128x120.png needs a cell for each group but the first'
    for n, group in enumerate(groups):
        cell = [list(r) for r in panels[n * 92:n * 92 + 92]]
        while all(v is None for v in cell[-1]): cell.pop()
        if n: bars.append((len(rows) + len(cell) // 2, len(rows) + len(cell)))
        if n:   # all between a panel's white edges is its window
            for x in range(128):
                y = [j for j in range(len(cell)) if cell[j][x] is not None]
                for j in y[2:-2]: cell[j][x] = -1
            wins.append((len(rows), len(rows) + len(cell)))
        rows += [list(r) for r in cell]
        if not n: gap(18); continue   # the logo says the name of the game
        first, *names = [l.strip() for l in group.split('\n')]
        box = [list(r) for r in boxes[(n - 1) * 120:n * 120]]; write(box[20:29], boxfont.bold(first), Gold)
        for i, l in enumerate(names): write(box[34 + i * 10:43 + i * 10], l, [9] * 9)
        while all(v is None for v in box[0]): box.pop(0)
        while all(v is None for v in box[-1]): box.pop()
        free = [[None] * 128] * (16 if n % 2 else 10)   # a bar with a texture is taller
        for r in free + box + free: rows.append(list(r))   # in the middle of the bar between two panels
    for n, (a, below) in enumerate(bars):
        if n % 2: continue
        at = below - 12   # the panel's slanted edge starts there
        for y in range(a, bars[n + 1][0]): rows[y] = [textures[n // 2 * 170 + y - at][x] if v is None else v for x, v in enumerate(rows[y])]
    rows = [[v or 0 for v in r] for r in rows]
    return [[None if v == -1 else v for v in r] for r in rows + end], wins

def rollFilm(front, wins, art, loop):
    """The end credits as finished pictures, one for each row they move (Story.h, roll). The drawings behind the windows move 7 rows while the front moves 10, a
    drawing and its window have the same middle in the middle of the screen. art: cells of 102 rows (spikes/credits-menu/windows.py of the workspace), loop: the end
    picture's rows 54 to 101 in its steps, it moves all the time and stands at its first step when the roll stops."""
    pack = lambda r: int.from_bytes(bytes((a or 0) | (b or 0) << 4 for a, b in zip(r[::2], r[1::2])), 'big')
    rows = [pack(r) for r in front]; holes = [pack([15 * (v is None) for v in r]) for r in front]; art = [None if None in r else pack(r) for r in art]; loop = [pack(r) for r in loop]
    last = len(rows) - 128; out = bytearray()
    for t in range(last + 1):
        now = rows[t:t + 128]
        for n, (a, b) in enumerate(wins):
            at = round(.7 * (t + 64) - .7 * (a + b) / 2) - 64 + 51   # the row of the drawing at the top of the screen
            for y in range(max(0, a - t), min(128, b - t)):
                if holes[t + y]:
                    assert 0 <= at + y < 102 and art[n * 102 + at + y] is not None, f'the end credits: the drawing behind panel {n + 1} is too short'
                    now[y] |= art[n * 102 + at + y] & holes[t + y]
        step = (t - last) // 2 * 48 % len(loop)
        for y in range(48):
            if last + 54 + y - t < 128: now[last + 54 + y - t] = loop[step + y]
        for r in now: out += r.to_bytes(64, 'big')
    return bytes(out)

def leadSets(P, C, tints):
    """The finished sets of 16 colors that depend on the characters (Leads.h). P: the scenes' sets (the map, the black screen, the battle),
    C: the characters' sets (9 bands, the picker, a spare one, the VS screen, then with Wicket: the picker, the VS screen, the one against Pip), tints: each character's dark and light color.
    -> the map's, the black screen's and the battle's sets of each pair (who of player 1 * 10 + who of player 2, 0 no character: pairOf in Turn.h), then the
    others in the order of ColorsBand, ColorsExplain, ColorsPick and ColorsVs. A set nobody asks for (no character there) is black."""
    Mira, Pip, Sable, Wicket = 1, 2, 7, 9   # Match.h
    dark = lambda w: tints[w - 1][0]
    light = lambda w: 0xFFFF if w == Sable else tints[w - 1][1]   # Sable's units have white accents
    def army(s, a, b, lit, band=0):   # 2: the accents of player 1's units (Mira's without a character), 7 and 15: player 2's army
        s = list(s)
        if band != Pip: s[2] = (light if lit else dark)(a or Mira)   # Pip's shirt needs 2 on her band
        if b:
            s[7] = dark(b)
            if lit: s[15] = light(b)
        return s
    def explain(side, a, b):   # side 2 has its accent in 15 and the bar's gray in 8, as its pictures are numbered
        w = (a, b)[side]
        if not w: return [0] * 16
        s = list(C[w - 1])
        if side: s[15], s[14], s[8] = s[14], s[8], P[0][8]
        else: k = charpics.gray(s); s[8], s[k] = s[k], s[8]   # the bar's empty steps are 8 there too, and charpics.own turned the picture
        s = army(s, a, b, False, w)
        if not side: s[2], s[14] = tints[a - 1][1], P[0][14]   # side 1 has it in 2, its flags and units stay light blue
        return s
    def versus(a, b):
        if not (a and b): return [0] * 16
        s = list(C[11 if Wicket not in (a, b) else 14 if Pip in (a, b) else 13]); s[3], s[11] = tints[b - 1][1], tints[a - 1][1]
        return s
    def battle(a, b):   # 11 and 6: the light color of each side's character, also in the units' marks of player 2
        s = list(P[2])
        for i, w in ((11, a), (6, b)):
            if w: s[i] = tints[w - 1][1]
        return s
    pairs = [s for a in range(10) for b in range(10) for s in (army(P[0], a, b, True), army(P[1], a, b, True), battle(a, b))]
    bands = [army(C[w - 1], a, b, False, w) for w in range(1, 10) for a in range(10) for b in range(10)]
    explains = [explain(side, a, b) for side in (0, 1) for a in range(10) for b in range(10)]
    picks = [C[i][:11] + [tints[w][1]] + C[i][12:] for w in range(9) for i in [12 if w == 8 else 9]]
    vs = [versus(a, b) for a in range(10) for b in range(10)]
    return pairs, bands + explains + picks + vs

def effects():   # Assets/Music/effects.txt in places of 72 bytes, 7 a block, for playSound (Music.h): where layer 2 starts (0: none), its steps, 255 after each layer
    places, order = [], re.search(r'enum : uint8_t \{ (SoundConfirm.*?) \}', open(os.path.join(GAME, 'Music.h')).read(), re.S)[1].replace('Sound', '').replace(',', ' ').split()
    for line in open(os.path.join(ROOT, 'Assets/Music/effects.txt')):
        words = line.split('#')[0].split()
        if not words: continue
        if words[0].isalpha():
            places.append(bytearray(1)); i = len(places) - 1
            assert words[0] == order[i] and (words[1:] == ['loop']) == (i >= order.index('Plane')), f'effects.txt: {line}'
        elif words == ['+']: places[-1].append(255); places[-1][0] = len(places[-1])
        else:
            wave, note, volume, fade, slide, length = map(int, words)
            assert 0 <= wave < 255 and 0 <= note < 120 and 0 <= volume < 107 and length > 0, f'effects.txt: {line}'
            places[-1] += struct.pack('3B2bB', wave, note, volume, fade, slide, length)
    assert len(places) == len(order) and max(map(len, places)) < 72, 'effects.txt: a sound is missing or too long'
    places = [bytes(p + b'\xff').ljust(72, b'\0') for p in places]
    return b''.join(b''.join(places[i:i + 7]).ljust(512, b'\0') for i in range(0, len(places), 7))

def test():
    color.test()
    nets.test()
    rows = [[(x // 9 + y // 12) % 16 if (x * 7 + y * 3) % 5 else None for x in range(60)] for y in range(50)]
    p = pieces(rows, 3, -9)
    assert all(len(q) <= MaxPiece for q in p) and [r[:60] for r in paint(p, 80, 50, 3, -9)] == rows
    rows = [[(x + y) // 5 % 11 if (x - 28) ** 2 + (y - 40) ** 2 < 1500 else None for x in range(56)] for y in range(80)]
    assert paint(fewest(rows), 56, 80) == rows
    rows = [[None] * 5, [None, 5, 9, None, 7], [None] * 5, [None, None, None, 1, None]]
    assert packed(rows, -4, 2) == bytes([3, 3, 252, 0x03, 0x60, 0x0A, 0x04, 0, 0x11, 0x20])
    assert outline([[5]]) == [[None, 9, None], [9, 5, 9], [None, 9, None]] and outline([[5]], True)[0] == [None] * 3
    print('dxcard: test ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main([a.upper() for a in sys.argv[1:]] or [mapconv.mapName(f) for f in mapconv.mapFiles(MAPS) if not f.startswith('Story/')])
