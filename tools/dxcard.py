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
#   Units first, 2 places each (one block): picture = ((side * 20 + kind) * 2 + back) * 8 + step. The left facings are mirrored by the game.
#   Color sheets: Assets/GamespritesColor/map/unitsAldren_24x24.png and unitsEnemy_24x24.png, drawn without an outline: it is added here, white,
#   1 pixel outside. A side without a color sheet gets the gray one of Gamesprites/units, painted, with the outline it has.
# - the map picture, 4 bits a pixel, five times, so whatever is needed again takes few reads:
#   V: blocks 4 wide, 256 high. H: 256 wide, 4 high (the new edge of a pan). S: 32 x 32 (any rectangle).
#   U: one block per tile, the 26 x 39 pixels a unit on it can cover. C: two blocks per tile, the 48 x 24 of the cursor.
# - the nets of the screens made of finished pictures (nets.py), in the data part: where each button leads.
# - the songs (block MusicBlock on), made by songs.py from Assets/Music/tunes.txt, 16 pieces of 32 bytes a block.
import multiprocessing, os, re, struct, sys
from PIL import Image, ImageOps
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mapconv, unitsheet, arrowart
import standin_colors as color
import story, songs, screens, boxfont, continentwater, menupics, charpics, prompts, features, nets

ROOT = os.path.dirname(HERE)
MAPS, ART = os.path.join(ROOT, 'Assets/MapData'), os.path.join(ROOT, 'Assets/Gamesprites')
GAME = os.path.join(ROOT, 'ArduwarsDX')
Kinds = 20   # rows of a color unit sheet, as KindCount (Match.h). The gray sheets of unitsheet.py stay at 19: they have no Ram
SheetOrder = [0, 1, 2, 18, 3, 19] + list(range(4, 18))   # the kind of each row of the color unit sheets: Soldier, Mech, Specops, Bulwark, Scout, Ram, Assist, then as the kinds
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
    row = SheetOrder.index(kind)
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
    return outline(rows, 10 <= kind < 14)

def outline(rows, plane=False):   # a plane has no room for it above its first row (the map under it, U, ends there)
    h, w = len(rows), len(rows[0])
    at = lambda x, y: rows[y][x] if 0 <= x < w and 0 <= y < h else None
    ring = lambda x, y: 9 if (y >= 0 or not plane) and any(at(x + a, y + b) is not None for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))) else None
    return [[ring(x, y) if at(x, y) is None else at(x, y) for x in range(-1, w + 1)] for y in range(-1, h + 1)]

def twoPieces(rows, x0, y0):   # one piece, else cut across or down, as near the middle as each half has at most 7 colors, else two that overlap. None: it does not fit
    def cut(rows, x, y):   # three pieces when a row has more than 7 colors: too many
        try: return pieces(rows, x, y)
        except ValueError: return [None] * 3
    p = cut([r[:] for r in rows], x0, y0)
    if len(p) == 1: return p
    for down in (False, True):
        n = len(rows[0]) if down else len(rows)
        for c in sorted(range(1, n), key=lambda c: abs(2 * c - n)):
            p = (cut([r[:c] for r in rows], x0, y0) + cut([r[c:] for r in rows], x0 + c, y0) if down
                 else cut([r[:] for r in rows[:c]], x0, y0) + cut([r[:] for r in rows[c:]], x0, y0 + c))
            if len(p) == 2: return p
    n, has = len(rows), lambda part: {v for r in part for v in r if v is not None}   # else both halves hold the rows from b to a and share their colors there, as few rows as it takes
    for a, b in sorted(((a, b) for a in range(1, n + 1) for b in range(a)), key=lambda q: (q[0] - q[1], abs(sum(q) - n))):
        up, low = has(rows[:b]), has(rows[a:])
        for v in sorted(has(rows) - up - low): (up if len(up) < 7 else low).add(v)
        if max(len(up), len(low)) > 7: continue
        p = (cut([r[:] if y < b else [v if v in up else None for v in r] for y, r in enumerate(rows[:a])], x0, y0)
             + cut([r[:] if y >= a else [None if v in up else v for v in r] for y, r in enumerate(rows)][b:], x0, y0 + b))
        if len(p) == 2: return p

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

def layouts(pic, w, h, grid, s='Map'):   # the map picture as V, H, S, U, C, the start of each and blocks per row of V, H, S
    W, H = (w + h) * 24 + 2 * Left, (w + h) * 12 + 48 + Top
    W, H = (W + 255) // 256 * 256, (H + 255) // 256 * 256
    big = Image.new('RGB', (W, H), color.rgb(color.Sets[s][0]))
    big.paste(pic.convert('RGB').crop((0, 0, W - Left, H - Top)), (Left, Top))
    known = {**color.Index[s], (0, 0, 0): 0}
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
    parts.append(b''.join(cut(x + 11, y + 10 - l - 14, 26, 39) for x, y, l in tiles))
    parts.append(b''.join(cut(x, y + 16, 48, 12) + cut(x, y + 28, 48, 12) for x, y, l in tiles))
    return parts, px, W

def topPictures(mapsDir):   # the tops and covers of mapconv.main, as pictures: (rows, x, y)
    gray, sheet = mapconv.loadSheet(mapsDir)
    S = mapconv
    colored = color.cells(color.art('tiles.png'), 48, 64)
    slots = [*range(S.TerrainTiles), *S.ExtraSlots]; assert len(gray) == len(slots)
    terrain = [colored[i].crop((0, 16, 48, 64)) for i in slots]
    sheet = [colored[i] for i in (*range(S.TerrainTiles, S.TerrainTiles + 10), *S.NewHQSlots)]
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
    # the airport's runway lies flat over the next tile: only the map picture holds that part, a unit there stands on it
    Airport = S.BuildingKinds.index('Airport')
    def flat(p, x0, y0):
        p = p.copy()
        for y in range(p.height):
            for x in range(p.width):
                if x + x0 >= 32 and y + y0 >= 20: p.putpixel((x, y), (0, 0, 0, 0))
        return p
    out[Airport] = (flat(*out[Airport]),) + out[Airport][1:]
    covers = []
    for i, b in enumerate(buildings):
        f = b.convert('RGBA').crop((0, b.height - 68, 48, b.height - 20))
        for y in range(48):
            for x in range(48):
                if i in hqs and (x + y) % 2 and y - 20 + 1.5 < 16 + abs(x + 0.5 - 24) / 2: f.putpixel((x, y), (0, 0, 0, 0))
        covers.append((flat(f, 0, -20) if i == Airport else f, 0, -20))
    return gray, terrain, buildings, out + covers, topOf

TilePieces, CoverAt = 12, 4   # pieces per tile of a map: 4 for its top, 8 for a building's whole picture (cover)
def seven(r):   # a row cut out of a map can hold trees and grass in front too: over 7 colors, the rarest take the nearest other color
    used = sorted({v for v in r if v is not None}, key=lambda v: (r.count(v), v))
    keep = used[-7:]; near = {v: v if v in keep else min(keep, key=lambda k: sum((a - b) ** 2 for a, b in zip(color.RGB[v], color.RGB[k]))) for v in used}
    return [None if v is None else near[v] for v in r]
def tileTops(px, W, w, h, grid, blds, topPics):   # every top and cover cut out of the map picture itself, so it looks the same drawn over a unit
    out = [bytes(8)] * (w * h * TilePieces)
    def put(c, r, at, room, top, x, y):
        im, dx, dy = topPics[top]
        rows = [[None if v is None or y + dy + Top + j < 0 else px[(y + dy + Top + j) * W + x + dx + Left + i] for i, v in enumerate(q)] for j, q in enumerate(indexes(im))]
        p = pieces([seven(r) for r in rows], dx, dy)
        if len(p) > room:   # trees in front of a building: 7 colors for the whole cut instead of a row
            all7 = seven([v for r in rows for v in r]); p = pieces([all7[i:i + len(rows[0])] for i in range(0, len(all7), len(rows[0]))], dx, dy)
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
            out.append((line[0].split('=')[0].strip() if '=' in line[0] else None, ''.join(n.ljust(12, '\0') for n in line[1].split('|')) if '|' in line[1] else boxfont.text(line[1])))
    return out

def runJob(f): return job(f)

def main(names):
    head = ['// Made by tools/dxcard.py. Do not edit. The places of everything in AWDATA.BIN on the SD card.', '#pragma once', '#include <stdint.h>']
    const = lambda name, v: head.append(f'constexpr uint32_t {name} = {v};')
    gray, terrain, buildings, topPics, topOf = topPictures(MAPS)

    # ---- the pieces ----
    lines, table = [], []
    for side in range(2):
        for kind in range(Kinds):
            for col in range(16):   # front-right steps 0-7, back-right steps 0-7
                rows = unitRows(side, kind, col)
                p = twoPieces(rows, -1, -1)
                if not p: sys.exit(f'player {side + 1}, unit row {SheetOrder.index(kind) + 1}, column {col + 1}: too many colors')
                assert [r[:26] for r in paint(p, 40, 26, -1, -1)] == rows
                lines += [q[:4] + bytes([q[4] | len(p) - 1 - i]) + q[5:] for i, q in enumerate(p)] + [bytes(8)] * (2 - len(p))   # the unused nibble: how many follow
    def add(name, pics):
        head.append(f'constexpr uint8_t {name} = {len(table)};')
        for im, x, y in pics:
            p = pieces(indexes(im), x, y)
            table.append((len(lines), len(p)))
            lines.extend(p)
    def frames(f, w, h): return color.cells(color.art(f), w, h)
    add('PicTops', topPics)   # 16 tops, then 16 covers
    add('PicCursor', [(im, 0, 0) for im in frames('cursor_48x24.png', 48, 24)])
    add('PicMarks', [(im, 0, 0) for im in frames('marks_16x16.png', 16, 16)])
    add('PicSandbags', [(im, 0, 0) for im in frames('sandbags_24x8.png', 24, 8)])
    arrows = color.art('arrow_48x24.png')
    add('PicArrow', [(arrowart.slot(arrows, i), 0, 0) for i in arrowart.SLOTS])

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
    for name, f, w in (('Face', 'portraits_56x80.png', (56, 80)), ('Flag', 'storyFlag_32x32.png', (32, 32)), ('Badge', 'victoryBadge_32x32.png', (32, 32)), ('Fog', 'continentFog_72x72.png', (72, 72))): cells(name, C(f), grid(C(f), *w), done=True)
    const('FlagFrames', C('storyFlag_32x32.png').width // 32)
    screens.sprites(cells, color, ART, head, dict(texts()))   # battle, menus, dust
    if len(lines) % 2: lines.append(bytes(8))   # a map's pieces start a block
    const('MapPieces', len(lines))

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
    commonPieces = len(lines)
    colored = color.cells(color.art('tiles.png'), 48, 64)
    pics, records = {k: colored[k] for k in mapconv.SceneryNames}, []
    bridges = [colored[i] for i in (mapconv.TerrainTiles + mapconv.SheetBridge, mapconv.TerrainTiles + mapconv.SheetBridge + 1, *mapconv.LandBridge, *mapconv.BridgeJoints)]
    strip, routeData = bytearray(), bytearray()
    off = [0, 0]   # how far a building's picture sits off its tile at most, on all maps
    def draw(f):   # the slow part of a map: its pictures
        path = os.path.join(MAPS, f)
        w, h, tiles, blds, decks = mapconv.loadMap(path, gray, buildings)
        scenery, shifted = mapconv.loadScenery(path, w, h, tiles, decks)
        parts = mapconv.shiftedParts(shifted, w, h, tiles, decks, pics)
        under, over, custom = mapconv.loadCustom(path, h, lambda im: im.convert('RGBA'))
        custom = {k: color.custom(k[1], im) for k, im in custom.items()}
        scenery = sorted(scenery + under, key=lambda p: p[3])
        # ponytail: one still picture of the sea (wave step 0). The glints need the other 15 on the card and reads to show them.
        pic, _, _ = mapconv.bake(w, h, tiles, blds, terrain, buildings, decks, bridges, scenery, {**pics, **custom}, over, parts)
        grid = [((topOf[t] + 1) << 4 if t in topOf else 0) | mapconv.terrainKind(t) for t in tiles]
        for c, r, d in decks: grid[r * w + c] = mapconv.Road | mapconv.Bridge
        parts, px, W = layouts(pic, w, h, grid)
        return w, h, tiles, blds, grid, parts, W, tileTops(px, W, w, h, grid, blds, topPics)
    global job
    job = draw
    with multiprocessing.get_context('fork').Pool() as pool: drawn = pool.map(runJob, files, 1)   # all maps side by side
    for f, (goal, line), (w, h, tiles, blds, grid, parts, W, tops) in zip(files, goals, drawn):
        path = os.path.join(MAPS, f)
        mapBlocks = (len(lines) - commonPieces) // 2
        lines += tops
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
        ram = bytearray(grid)
        for b in blds: ram[b[1] * w + b[0]] |= 0xF0   # a building's tile is tall tile number 15: its top is the building's own (drawFront in MapView.h)
        ram = bytes(ram)
        for c, r, k, o, px, py, m in blds:   # AWBld (MapView.h)
            dx, dy = px - (c - r) * 24 - (h - 1) * 24, py - (c + r) * 12
            off[:] = max(off[0], abs(dx)), max(off[1], abs(dy))
            ram += bytes([c, r, k + 16 * mapconv.picture(k, o, m)]) + struct.pack('2b', dx, dy)
        ram += late
        sb = len(strip) // 512
        starts = [sb + sum(map(len, parts[:i])) // 512 for i in range(5)]
        strip += b''.join(parts)
        routeAt = len(routeData)
        kinds = [g & 7 for g in grid]
        for b in blds:
            if b[2] == 4: kinds[b[1] * w + b[0]] = 7   # as mapconv.main
        routeData += mapconv.routes(w, h, kinds, blds)
        records.append(struct.pack('<4B7IH2x', w, h, len(blds), W // 256, *starts, mapBlocks, routeAt, len(ram))   # AWMapHeader
                       + bytes(start) + goal + bytes([at & 255, at >> 8]) + ram)
        print(f'{f}: {w}x{h}, {len(blds)} buildings, {len(ram)} bytes in RAM, map blocks {[len(p) // 512 for p in parts]}')
    parts, _, W = layouts(C('continentIso_128x128.png'), 16, 17, [0] * 272, 'Story')   # 768x384
    const('ContinentStrip', len(strip) // 512); const('ContinentWide', W // 256)
    head.append('const uint16_t continentPart[3] = { ' + ', '.join(str(sum(map(len, parts[:i])) // 512) for i in range(3)) + ' };')
    strip += b''.join(parts[:3])
    src = features.script(open(os.path.join(ROOT, 'Assets/Story/story.txt')).read()).replace('ARDUWARS FX', 'ARDUWARS DX')   # the FX game's script, with this game's name
    end = C('endCard_128x128.png'); assert end.size == (128, 128), 'the end picture is one screen'
    cast, _, credits, _ = story.parse(src)
    roll = rollStrip(story.sceneBytes(credits, cast), indexes(C('rollPanels_128x92.png'), 'Roll'), indexes(C('rollBoxes_128x120.png'), 'Roll'), indexes(C('rollTextures_128x170.png'), 'Roll'), indexes(end, 'Roll'))   # its rows and its windows
    loop = indexes(C('endLoop_128x48.png'), 'Roll'); assert loop[:48] == indexes(end, 'Roll')[54:102], 'endLoop_128x48.png does not start with the end picture'
    film = rollFilm(*roll, indexes(C('rollArt_128x102.png'), 'Roll'), loop)
    const('RollFilm', len(strip) // 512); const('RollLast', len(film) // 8192 - 1); strip += film   # 16 blocks for each row the roll moves
    const('EndLoop', len(strip) // 512); const('EndSteps', len(loop) // 48); strip += screens.screen(Image.frombytes('L', (128, len(loop)), bytes(sum(loop, []))))   # the end picture's rows that move, 6 blocks a step
    const('HackStrip', len(strip) // 512); strip += screens.hack(color, C, dict(texts()))
    strip += screens.strips(len(strip) // 512, const, color, ART)
    menu, menuData = menupics.load(); menuData, answers = menupics.own(menu, menuData); menuAt = len(strip) // 512; strip += menuData + bytes(menupics.IndexBlocks * 512)   # the last blocks: a text's place among the pictures, below
    chars, charData = charpics.load(); charData = charpics.own(chars, charData); charAt = len(strip) // 512; strip += charData
    const('PromptStamp', len(strip) // 512 - menuAt - menu['bake']); strip += prompts.data(dict(texts()))   # from BakeBlock on, as the menus' pictures
    const('BarFilm', len(strip) // 512 - menuAt - menu['bake']); strip += prompts.bars(story.parse(features.script(open(os.path.join(ROOT, 'Assets/Story/story.txt')).read()))[1])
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
    for i, m in enumerate(pick): c = sum(f <= i for f in firsts) - 1; data += bytes([m, firsts[c - 1], firsts[(c + 1) % len(firsts)]])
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
    data += bytes(-(len(data) + 2 + 23) % 128)   # a read of the card's data brings 128 bytes: so none cuts a mission's camera and scenes, or its map and goal, in two (15 missions)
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
    tables = b''.join(struct.pack('<H5bx', a, n, *box(lines[a:a + n])) for a, n in table[32:])   # Tables.h: AWTables, in its order
    tables += numberTable('fogSpots', 'h')
    tables += b''.join(struct.pack('4b', *box(lines[a:a + n])) for a, n in table[:32])
    for name in 'instruments attackTable unitStats unitSounds unitMove unitPrice unitSight shopOrder'.split(): tables += numberTable(name)
    tables += bytes(len(tables) % 2)   # the struct ends on an even place
    const('TablesBlock', len(data) // 512); const('TablesSize', len(tables))
    data += tables.ljust(1024, b'\0'); assert len(tables) <= 1024
    const('pairColors', len(data)); data += b''.join(struct.pack('<16H', *s) for s in pairSets); data += bytes(-len(data) % 512)   # 64 bytes a pair: the map, the black screen
    const('Nets', len(data)); data += net.data(); assert len(data) < 1 << 22, 'the game reads the data part up to 4 MB'
    for name, n in netNumbers.items(): const(name, n)
    const('SoundBlock', len(data) // 512); data += effects()
    const('RouteData', len(data))
    routeStart = len(data)
    data += routeData + bytes(-len(routeData) % 512)
    const('PieceBlock', len(data) // 512)
    const('StripBlock', len(data) // 512 + pieceBlocks)
    for a in recordAt:   # the places on the card, now that they are known
        v = struct.unpack_from('<7I', data, a + 4); struct.pack_into('<7I', data, a + 4, *(x + len(data) // 512 + pieceBlocks for x in v[:5]), v[5], v[6] + routeStart)
    const('NewColors', (len(data) // 512 + pieceBlocks + menuAt) * 512); const('BakeBlock', len(data) // 512 + pieceBlocks + menuAt + menu['bake'])   # the menus' colors and pictures
    const('ColorsChar', (charAt - menuAt) * 16)   # the 9 leaders on the dark map, the picker and VS screen, the dark battle: what leadSets starts from
    for name, n in chars['at'].items(): const(name, charAt - menuAt - menu['bake'] + n)   # from BakeBlock on, as the menus' pictures
    const('LeadStrip', charAt + chars['at']['CharScreen'])   # the picker's screens, from StripBlock on
    const('SableGray', chars['tints'][6][1])   # Sable's boxes (boxColor)
    const('MusicBlock', len(data) // 512 + pieceBlocks + len(strip) // 512)
    head.append('struct AWPicture { uint16_t first; uint8_t count; int8_t x0, y0, x1, y1; };   // its pieces and the box around them')
    pic = lambda rows: ', '.join(f'{{ {a}, {n}, {", ".join(map(str, box(lines[a:a + n])))} }}' for a, n in rows)
    head.append('// Of the 32 tops only the box is needed.\nstruct AWBox { int8_t x0, y0, x1, y1; };')
    head.append('const AWBox topBoxes[] = { ' + ', '.join(f'{{ {", ".join(map(str, box(lines[a:a + n])))} }}' for a, n in table[:32]) + ' };')
    tops = [box(lines[a:a + n]) for a, n in table[:16]]   # edgeTops (MapView.h) looks only at the tiles whose top can reach a rectangle
    head.append(f'constexpr int8_t TopsX0 = {min(b[0] for b in tops) - off[0]}, TopsY0 = {min(b[1] for b in tops) - off[1]}, TopsX1 = {max(b[2] for b in tops) + off[0]}, TopsY1 = {max(b[3] for b in tops) + off[1]};   // the box around every top, a building as far off its tile as any is')
    head.append(f'const AWPicture morePictures[] = {{ {pic(table[32:])} }};\n#define pictures (morePictures - 32)')
    out = bytes(data) + b''.join(p.ljust(256, b'\0') for p in lines).ljust(pieceBlocks * 512, b'\0') + bytes(strip) + notes.ljust(-(-len(notes) // 512) * 512, b'\0')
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
        s = army(s, a, b, False, w)
        if not side: s[2], s[14] = tints[a - 1][1], P[0][14]   # side 1 has it in 2, the top bar stays light blue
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

def numberTable(name, code='B'):   # the table `name` of the game's headers as bytes. In its braces: numbers, names of enums and constants, ROW (Rules.h)
    src = re.sub(r'//.*', '', ''.join(open(os.path.join(GAME, f)).read() for f in sorted(os.listdir(GAME)) if f.endswith('.h') and f != 'card.h'))
    names = {}
    for body in re.findall(r'enum : uint8_t \{(.*?)\}', src, re.S):
        n = -1
        for item in filter(None, map(str.strip, body.split(','))):
            key, _, value = item.partition('='); n = int(value, 0) if value else n + 1; names[key.strip()] = n
    names.update((k, int(v)) for k, v in re.findall(r'\b(\w+) = (\d+)[,;]', ' '.join(re.findall(r'constexpr uint8_t [^;{]*;', src))))
    names['ROW'] = lambda *v: [a << 4 | b for a, b in zip(v[::2], (*v[1::2], 0))]   # attackTable: two numbers in a byte
    body = re.search(rf'const \w+ {name}\[[^=]*= (\{{.*?\}});', src, re.S)[1]
    flat = lambda v: [x for y in v for x in flat(y)] if isinstance(v, list) else [v]
    values = flat(eval(re.sub(r'(?<=\d)UL\b', '', body).replace('{', '[').replace('}', ']'), names))
    return struct.pack(f'<{len(values)}{code}', *values)

def test():
    color.test()
    nets.test()
    rows = [[(x // 9 + y // 12) % 16 if (x * 7 + y * 3) % 5 else None for x in range(60)] for y in range(50)]
    p = pieces(rows, 3, -9)
    assert all(len(q) <= MaxPiece for q in p) and [r[:60] for r in paint(p, 80, 50, 3, -9)] == rows
    rows = [[(x + y) // 5 % 11 if (x - 28) ** 2 + (y - 40) ** 2 < 1500 else None for x in range(56)] for y in range(80)]
    assert paint(fewest(rows), 56, 80) == rows
    rows = [[x // 12 + y // 4 if (x + y) % 23 else None for x in range(24)] for y in range(24)]   # up to the edges, 7 colors and the outline
    p = twoPieces(outline(rows), -1, -1)
    assert len(p) == 2 and [r[:26] for r in paint(p, 40, 26, -1, -1)] == outline(rows)
    assert outline([[5]]) == [[None, 9, None], [9, 5, 9], [None, 9, None]] and outline([[5]], True)[0] == [None] * 3
    print('dxcard: test ok')

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']: test()
    else: main([a.upper() for a in sys.argv[1:]] or [mapconv.mapName(f) for f in mapconv.mapFiles(MAPS) if not f.startswith('Story/')])
