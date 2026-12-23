# Packs all data of Arduwars DX (CHGame) into one file for the SD card.
# usage: python3 tools/dxcard.py [MAP ...]     map names without .tmx, default: BLIND DUEL   (needs Pillow)
#        python3 tools/dxcard.py --test        runs its own check
# Reads Assets/, writes ArduwarsDX/sdcard/AWDATA.BIN and ArduwarsDX/card.h (the places in it).
#
# A card block is 512 bytes and takes about 1 ms, so the file is laid out by what is read together:
# - data (block 0 on): the texts and the map records, read byte by byte in windows of 128 bytes (Card.h, FX::seekData).
# - pieces (block PieceBlock on): every sprite, 2 pieces of up to 224 bytes in a block, so one read brings a whole unit
#   picture. A piece: cells of 8 pixels per row, rows, x, y (int8), its 7 colors out of the 16 (4 bits each, the first
#   nibble unused), then 3 bits a pixel (0 see-through), 3 bytes a cell. A bigger picture is cut into pieces.
#   Units first: piece = ((side * 19 + kind) * 2 + back) * 8 + step. The left facings are mirrored by the game.
# - the map picture, 4 bits a pixel, five times, so whatever is needed again takes few reads:
#   V: blocks 4 wide, 256 high. H: 256 wide, 4 high (the new edge of a pan). S: 32 x 32 (any rectangle).
#   U: one block per tile, the 24 x 40 pixels a unit on it can cover. C: two blocks per tile, the 48 x 24 of the cursor.
import os, sys
from PIL import Image, ImageOps
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mapconv, unitsheet, arrowart
import standin_colors as color

ROOT = os.path.dirname(HERE)
MAPS, ART = os.path.join(ROOT, 'Assets/MapData'), os.path.join(ROOT, 'Assets/Gamesprites')
GAME = os.path.join(ROOT, 'ArduwarsDX')
MaxPiece, Left, Top = 224, 48, 24   # Left, Top: the map picture starts this far left of and above tile (0, 0)'s picture

def indexes(im):   # rows of palette numbers, None where see-through
    px = im.load()
    return [[None if px[x, y][3] < 128 else color.INDEX[px[x, y][:3]] for x in range(im.width)] for y in range(im.height)]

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
        if len(rows) == 1: sys.exit('a picture row has more than 7 colors')
        fit = min((MaxPiece - 8) // (3 * w), len(rows) - 1) if len(used) <= 7 else len(rows) // 2
        return pieces([r[:] for r in rows[:fit]], x0 + a, y0) + pieces([r[:] for r in rows[fit:]], x0 + a, y0 + fit)
    out = bytearray([w, len(rows), (x0 + a) & 255, y0 & 255]) + sum(v << 4 * (i + 1) for i, v in enumerate(used)).to_bytes(4, 'little')
    for r in rows:
        for b in range(w): out += sum((0 if v is None else used.index(v) + 1) << 3 * i for i, v in enumerate(r[b * 8:b * 8 + 8])).to_bytes(3, 'little')
    return [bytes(out)]

def box(parts):   # around the pieces: x0, y0, x1, y1
    s = lambda v: v - (v > 127) * 256
    return (min(s(p[2]) for p in parts), min(s(p[3]) for p in parts),
            max(s(p[2]) + p[0] * 8 for p in parts), max(s(p[3]) + p[1] for p in parts))

def paint(parts, w, h, x0=0, y0=0):   # the check: pieces back to rows
    out = [[None] * w for _ in range(h)]
    for p in parts:
        bw, n, x, y = p[0], p[1], p[2] - (p[2] > 127) * 256, p[3] - (p[3] > 127) * 256
        for j in range(n):
            for i in range(bw * 8):
                v = int.from_bytes(p[8 + (j * bw + i // 8) * 3:][:3], 'little') >> i % 8 * 3 & 7
                if v: out[y - y0 + j][x - x0 + i] = p[4 + v // 2] >> v % 2 * 4 & 15
    return out

def lift(g): return 5 if g & 8 else 9 if g & 15 == 2 else 4 if g & 15 == 6 else 0   # liftAt in MapView.h

def layouts(pic, w, h, grid):   # the map picture as V, H, S, U, C, the start of each and blocks per row of V, H, S
    W, H = (w + h) * 24 + 2 * Left, (w + h) * 12 + 48 + Top
    W, H = (W + 255) // 256 * 256, (H + 255) // 256 * 256
    big = Image.new('RGB', (W, H), color.RGB[0])
    big.paste(pic.convert('RGB').crop((0, 0, W - Left, H - Top)), (Left, Top))
    known = {**color.INDEX, (0, 0, 0): 0}
    px = [known[v] for v in big.getdata()]
    def cut(x, y, bw, bh):   # 2 pixels a byte, the left one low, as the screen buffer
        out = bytearray()
        for j in range(y, y + bh):
            row = [px[j * W + i] if 0 <= i < W and 0 <= j < H else 0 for i in range(x, x + bw)]
            out += bytes(row[i] | row[i + 1] << 4 for i in range(0, bw, 2))
        return bytes(out).ljust(512, b'\0')
    parts = [b''.join(cut(x, y, bw, bh) for y in range(0, H, bh) for x in range(0, W, bw)) for bw, bh in ((4, 256), (256, 4), (32, 32))]
    at = lambda c, r: ((c - r) * 24 + (h - 1) * 24 + Left, (c + r) * 12 + Top)
    tiles = [(*at(c, r), lift(grid[r * w + c])) for r in range(h) for c in range(w)]
    parts.append(b''.join(cut(x + 12, y + 10 - l - 15, 24, 40) for x, y, l in tiles))
    parts.append(b''.join(cut(x, y + 16, 48, 12) + cut(x, y + 28, 48, 12) for x, y, l in tiles))
    return parts, px, W

def tops(mapsDir):   # the tops and covers of mapconv.main, as pictures: (rows, x, y)
    gray, sheet = mapconv.loadSheet(mapsDir)
    S = mapconv
    terrain = color.terrain(gray, S.water(gray)[0])
    sheet = [color.paint(b, color.Deck if S.SheetBridge <= i < S.SheetBridge + 2 else color.House) for i, b in enumerate(sheet)]
    buildings = sheet[:S.SheetHQ2] + [sheet[S.SheetLab], sheet[S.SheetHQ2], ImageOps.mirror(sheet[4])]
    newHQs = sheet[-2:]
    out, topOf = [S.cutTop(b) for b in buildings], {}
    for i, t in enumerate(terrain[:S.TerrainTiles]):
        top = S.cutTop(t) if i != S.HillTile else None
        if top: topOf[i] = len(out); out.append(top)
    out += [out[-1]] * (S.NewHQ1 - len(out)) + [S.cutTop(b) for b in newHQs]
    buildings += [Image.new('RGBA', (48, 64))] * (S.NewHQ1 - len(buildings)) + newHQs
    hqs = (0, S.HQ2, S.NewHQ1, S.NewHQ2)
    for i in hqs: out[i] = (S.seeThrough(out[i][0]),) + out[i][1:]
    covers = []
    for i, b in enumerate(buildings):
        f = b.convert('RGBA').crop((0, b.height - 68, 48, b.height - 20))
        for y in range(48):
            for x in range(48):
                if i in hqs and (x + y) % 2 and y - 20 + 1.5 < 16 + abs(x + 0.5 - 24) / 2: f.putpixel((x, y), (0, 0, 0, 0))
        covers.append((f, 0, -20))
    return gray, terrain, buildings, out + covers, topOf

TilePieces, CoverAt = 12, 4   # pieces per tile of a map: 4 for its top, 8 for a building's whole picture (cover)
def tileTops(px, W, w, h, grid, blds, topPics):   # every top and cover cut out of the map picture itself, so it looks the same drawn over a unit
    out = [bytes(8)] * (w * h * TilePieces)
    def put(c, r, at, room, top, x, y):
        im, dx, dy = topPics[top]
        rows = [[None if v is None or y + dy + Top + j < 0 else px[(y + dy + Top + j) * W + x + dx + Left + i] for i, v in enumerate(q)] for j, q in enumerate(indexes(im))]
        p = pieces(rows, dx, dy)
        if len(p) > room: sys.exit(f'the top on tile {c},{r} takes {len(p)} pieces')
        for i, q in enumerate(p): out[(r * w + c) * TilePieces + at + i] = q[:4] + bytes([q[4] | len(p) - 1 - i]) + q[5:]   # its unused nibble: how many follow
    for r in range(h):
        for c in range(w):
            g = grid[r * w + c]
            if g >> 4: put(c, r, 0, 4, (g >> 4) - 1, (c - r) * 24 + (h - 1) * 24, (c + r) * 12)
    for b in blds:
        n = mapconv.picture(*b[2:4], *b[6:])
        put(b[0], b[1], 0, 4, n, b[4], b[5]); put(b[0], b[1], CoverAt, 8, n + 16, b[4], b[5])
    return out

def texts():   # loca.txt: (name or None, text)
    out = []
    for line in open(os.path.join(ROOT, 'ArduwarsFX/fxdata/loca.txt')):
        line = line.split("'")
        if len(line) == 3 and 'string' in line[0] and not line[0].startswith('//'):
            out.append((line[0].split('=')[0].strip() if '=' in line[0] else None, line[1]))
    return out + [('LOCA_title', 'ARDUWARS DX')]   # texts only this game has

def main(names):
    head = ['// Made by tools/dxcard.py. Do not edit. The places of everything in AWDATA.BIN on the SD card.', '#pragma once', '#include <stdint.h>']
    const = lambda name, v: head.append(f'constexpr uint32_t {name} = {v};')
    gray, terrain, buildings, topPics, topOf = tops(MAPS)
    const('Colors', len(color.C565))
    head.append('const uint16_t palette[Colors] = { ' + ', '.join(f'0x{v:04X}' for v in color.C565) + ' };   // STAND-IN colors: 8 + n normal, n the same in the fog')

    # ---- the pieces ----
    lines, table = [], []
    for side, f in enumerate(('unitsAldren_24x24.png', 'unitsEnemy_24x24.png')):
        sheet = unitsheet.load(os.path.join(ART, 'units', f))
        for kind in range(19):
            for col in range(16):   # front-right steps 0-7, back-right steps 0-7
                rows = indexes(color.paint(sheet.crop((col * 24, kind * 24, col * 24 + 24, kind * 24 + 24)), color.Army[side]))
                p = pieces(rows)
                assert len(p) == 1, 'a unit picture must fit one piece'
                assert paint(p, 32, 24) == [r + [None] * 8 for r in rows]
                lines += p
    def add(name, pics):
        head.append(f'constexpr uint8_t {name} = {len(table)};')
        for im, x, y in pics:
            p = pieces(indexes(im), x, y)
            table.append((len(lines), len(p)))
            lines.extend(p)
    def frames(f, w, h, c=color.Paper): im = Image.open(os.path.join(ART, f)).convert('RGBA'); return [color.paint(im.crop((0, y, w, y + h)), color.Flag[y // h] if c is None and y < 2 * h else c or color.Paper) for y in range(0, im.height, h)]
    add('PicTops', topPics)   # 16 tops, then 16 covers
    add('PicCursor', [(im, 0, 0) for im in frames('map/cursor_48x24.png', 48, 24)])
    add('PicMarks', [(im, 0, 0) for im in frames('map/marks_16x16.png', 16, 16, None)])
    add('PicSandbags', [(im, 0, 0) for im in frames('map/sandbags_24x8.png', 24, 8, color.House)])
    arrows = Image.open(os.path.join(ART, 'map/arrow_48x24.png')).convert('RGBA')
    add('PicArrow', [(color.paint(arrowart.slot(arrows, i), color.House), 0, 0) for i in arrowart.SLOTS])

    # ---- the maps: records and strips ----
    files = [f for f in mapconv.mapFiles(MAPS) if not f.startswith('Story/') and mapconv.mapName(f) in names]
    if len(files) != len(names): sys.exit(f'not all of {names} are maps')
    data = bytearray(1)   # address 0 is no address
    text = [mapconv.mapName(f) for f in files]
    goals = [mapconv.mapGoal(os.path.join(MAPS, f)) for f in files]
    for _, line in goals:
        if line and line not in text: text.append(line)
    number = lambda i: 1 + sum(len(t) + 1 for t in text[:i])
    pics, records = color.scenery(mapconv.sceneryArt(MAPS)), []
    bridges = [color.paint(b, color.Deck) for b in mapconv.loadSheet(MAPS)[1][mapconv.SheetBridge:mapconv.SheetBridge + 2] + mapconv.landBridgeArt(MAPS)]
    strip = bytearray()
    for f, (goal, line) in zip(files, goals):
        path = os.path.join(MAPS, f)
        w, h, tiles, blds, decks = mapconv.loadMap(path, gray, buildings)
        scenery, shifted = mapconv.loadScenery(path, w, h, tiles, decks)
        parts = mapconv.shiftedParts(shifted, w, h, tiles, decks, pics)
        under, over, custom = mapconv.loadCustom(path, h)
        custom = {k: color.paint(im, color.House) for k, im in custom.items()}
        scenery = sorted(scenery + under, key=lambda p: p[3])
        # ponytail: one still picture of the sea (wave step 0). The glints need the other 15 on the card and reads to show them.
        pic, _, _ = mapconv.bake(w, h, tiles, blds, terrain, buildings, decks, bridges, scenery, {**pics, **custom}, over, parts)
        grid = [((topOf[t] + 1) << 4 if t in topOf else 0) | mapconv.terrainKind(t) for t in tiles]
        for c, r, d in decks: grid[r * w + c] = mapconv.Road | mapconv.Bridge
        parts, px, W = layouts(pic, w, h, grid)
        tileFirst = len(lines)
        lines += tileTops(px, W, w, h, grid, blds, topPics)
        blds.sort(key=lambda b: (b[0] + b[1], b[4]))
        first = [next((j for j, b in enumerate(blds) if b[0] + b[1] >= s), len(blds)) for s in range(w + h - 1)]
        money, units, late = mapconv.startSetup(path, w, h, tiles, blds)
        start = bytearray(mapconv.startData(w, h, grid, blds, mapconv.unitStarts(path), (money, units)))
        for i in (128 + 4 + 4, 128 + 4 + 6):   # the views' y: this screen is 64 rows higher, its middle 32 lower
            start[i:i + 2] = ((int.from_bytes(start[i:i + 2], 'little') - 32) & 0xFFFF).to_bytes(2, 'little')
        at = number(text.index(line)) if line else 0
        ram = bytes(grid) + bytes(late) + bytes(first)
        for c, r, k, o, px, py, m in blds: ram += bytes([c, r, k + 16 * mapconv.picture(k, o, m)]) + px.to_bytes(2, 'big', signed=True) + py.to_bytes(2, 'big', signed=True)
        sb = len(strip) // 512
        starts = [sb + sum(map(len, parts[:i])) // 512 for i in range(5)]
        strip += b''.join(parts)
        firstAt = len(grid) + len(late)
        records.append(bytes([w, h, len(blds), W // 256]) + b''.join(v.to_bytes(3, 'big') for v in starts) + tileFirst.to_bytes(2, 'big')
                       + len(ram).to_bytes(2, 'big') + firstAt.to_bytes(2, 'big') + (firstAt + len(first)).to_bytes(2, 'big')
                       + bytes(start) + goal + bytes([at & 255, at >> 8]) + ram)
        print(f'{f}: {w}x{h}, {len(blds)} buildings, {len(ram)} bytes in RAM, map blocks {[len(p) // 512 for p in parts]}')
    pieceBlocks = (len(lines) + 1) // 2
    const('mapList', len(data))
    data += bytes([len(records)])
    at = len(data) + 3 * len(records)
    for r in records: data += at.to_bytes(3, 'big'); at += len(r)
    for r in records: data += r
    const('mapText', len(data))
    for t in text: data += t.encode() + b'\0'
    for name, t in texts():
        if name: const(name, len(data))
        data += t.encode() + b'\0'

    data += bytes(-len(data) % 512)
    const('PieceBlock', len(data) // 512)
    const('StripBlock', len(data) // 512 + pieceBlocks)
    head.append('struct AWPicture { uint16_t first; uint8_t count; int8_t x0, y0, x1, y1; };   // its pieces and the box around them')
    head.append('const AWPicture pictures[] = { ' + ', '.join(f'{{ {a}, {n}, {", ".join(map(str, box(lines[a:a + n])))} }}' for a, n in table) + ' };')
    out = bytes(data) + b''.join(p.ljust(256, b'\0') for p in lines).ljust(pieceBlocks * 512, b'\0') + bytes(strip)
    os.makedirs(os.path.join(GAME, 'sdcard'), exist_ok=True)
    open(os.path.join(GAME, 'sdcard/AWDATA.BIN'), 'wb').write(out)
    open(os.path.join(GAME, 'card.h'), 'w').write('\n'.join(head) + '\n')
    print(f'card file: {len(out)} bytes: data {len(data)}, {len(lines)} pieces (biggest {max(map(len, lines))}), strips {len(strip)}')

def test():
    rows = [[(x // 9 + y // 12) % 16 if (x * 7 + y * 3) % 5 else None for x in range(60)] for y in range(50)]
    p = pieces(rows, 3, -9)
    assert all(len(q) <= MaxPiece for q in p) and [r[:60] for r in paint(p, 80, 50, 3, -9)] == rows
    print('dxcard: test ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main([a.upper() for a in sys.argv[1:]] or ['BLIND DUEL'])
