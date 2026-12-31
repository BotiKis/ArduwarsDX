#!/usr/bin/env python3
"""Builds the game for the boards Rev1 and Rev0, in place of `chgame build`: the parts of the program that Rooms.h takes out go behind the game's data in sdcard/AWDATA.BIN.
board.py [-D=FLAG ...]     run tools/dxcard.py first when there is no card file
The programs are build/rev1/release/ArduwarsDX.ino.bin and build/rev0/release/ArduwarsDX.ino.bin. One card file fits both: it has each board's parts.
The programs and the card file of one build belong together: ROOMS_ID in both, made from all sources and the board.
It stops when a function of a part is called where that part may not be there. How: every reference between functions comes from the linker (--emit-relocs).
A function outside that refers to one of part P and does not bring P itself (InRoom, DOOR) needs P, and so do those that refer to it. None of them may lie in
another part, or be where a program begins. Not seen: a call in a function that brings P, but behind the end of its InRoom.
"""
import glob, hashlib, os, re, struct, subprocess as sp, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]; GAME = ROOT / 'ArduwarsDX'; CARD = GAME / 'sdcard/AWDATA.BIN'
CH = next(p / 'CHGame' for p in ROOT.parents if (p / 'CHGame/tools/device.py').exists())
sys.path.insert(0, str(CH / 'tools')); import device
TOOL = sorted(glob.glob(os.path.expanduser('~/Library/Arduino15/packages/CHGame/tools/riscv-none-embed-gcc/*/bin')))[-1] + '/riscv-none-embed-'
rooms = open(GAME / 'Rooms.h').read()
PARTS = re.findall(r'Room_(\w+)', re.search(r'enum Room .*?;', rooms)[0])[1:]   # without none. The first one is `always`
BOARDS = 'rev1', 'rev0'   # in the order of their parts on the card (RoomsAt in Rooms.h)
BLOCKS, BYTES = (int(re.search(rf'{n} = (\d+)', rooms)[1]) for n in ('RoomBlocks', 'RoomBytes'))

def script():   # CHGame's linker script with the parts in front of the variables, one place for all of them
    t = open(CH / 'platform/board/arduino/CHGame/system/CH32X035/SRC/Ld/link_chgame_app.ld', encoding='latin-1').read()
    def put(at, new):
        nonlocal t; assert t.count(at) == 1, at; t = t.replace(at, new + at)
    put('    RAM   (xrw)', '    CARD  (r)   : ORIGIN = 0x90000000, LENGTH = 1M\n')
    put('    .dalign :', '    .room_always : { . = ALIGN(4); _always = .; KEEP(*(.room.always.*)) . = ALIGN(4); _room = .; } >RAM AT>CARD\n    OVERLAY : { '
        + ' '.join(f'.room_{p} {{ *(.room.{p}.*) . = ALIGN(4); }}' for p in PARTS[1:]) + ' } >RAM AT>CARD\n    .roomend (NOLOAD) : { . = ALIGN(4); _roomEnd = .; } >RAM\n')
    return t

def tool(name, *a): return sp.run([TOOL + name, *map(str, a)], capture_output=True, text=True, check=True).stdout

def build(flags=''):
    """Returns Rev1's build folder. The rooms of all boards are in the card file."""
    ld = GAME / 'build/rooms.ld'; ld.parent.mkdir(exist_ok=True); ld.write_text(script(), encoding='latin-1')
    h = hashlib.sha256((ld.read_text(encoding='latin-1') + flags).encode())
    for d in [GAME] + [device.LIBRARIES / n for n in ('CHGfx', 'CHGame', 'CHSd')]:
        for f in sorted(p for p in d.rglob('*') if p.suffix in ('.h', '.ino', '.cpp', '.c', '.S', '.inc') and 'build' not in p.relative_to(d).parts): h.update(f.read_bytes())
    first = int.from_bytes(h.digest()[:4], 'little') & ~7 | 2   # never 0. Bit 0 says in a block that one more comes, the two above it tell the boards apart
    number = {b: first + 2 * i for i, b in enumerate(BOARDS)}
    run = sp.run
    def own(cmd, *a, **k):   # chgame has no word for a linker script
        if list(cmd[:2]) == ['arduino-cli', 'compile']:
            p = lambda n, v: ['--build-property', f'{n}={v}']
            keep = '-R .room_*'   # the program file is without them
            cmd = cmd[:-1] + p('build.ldscript', '../' * 30 + str(ld)[1:]) + p('build.flags.ldflags', '-Wl,--emit-relocs') + p('compiler.elf2bin.extra_flags', keep) + p('compiler.elf2hex.extra_flags', keep) + cmd[-1:]
        return run(cmd, *a, **k)
    sp.run = own
    try:
        with ThreadPoolExecutor() as pool: outs = dict(zip(BOARDS, pool.map(lambda b: device.build(GAME, flags=f'-DROOMS_ID={number[b]}u {flags}'.strip(), board=b), BOARDS)))
    finally: sp.run = run
    for out in outs.values(): check(out / 'ArduwarsDX.ino.elf')
    place = int(re.search(r'RoomBlock = (\d+)', open(GAME / 'card.h').read())[1]) * 512
    if not CARD.exists() or CARD.stat().st_size < place: sys.exit('STOP. The card file is not there or not the one of card.h: run tools/dxcard.py')
    with open(CARD, 'r+b') as f:
        f.truncate(place)
        for i, (b, p) in enumerate((b, p) for b in BOARDS for p in PARTS):
            out = outs[b]; id = number[b]; tool('objcopy', '-O', 'binary', '-j', '.room_' + p, out / 'ArduwarsDX.ino.elf', out / 'room.bin'); b = (out / 'room.bin').read_bytes(); n = max(-(-len(b) // BYTES), 1)
            if n > BLOCKS: sys.exit(f'STOP. The part {p} has {len(b)} bytes, there is room for {BLOCKS * BYTES} on the card')
            f.seek(place + i * BLOCKS * 512)
            for k in range(n): f.write(struct.pack('<I', id | (k < n - 1)) + b[k * BYTES:(k + 1) * BYTES].ljust(BYTES, b'\0'))
        f.truncate(place + len(BOARDS) * len(PARTS) * BLOCKS * 512)
    for b, out in outs.items():
        size = {l.split()[0]: int(l.split()[1]) for l in tool('size', '-A', out / 'ArduwarsDX.ino.elf').splitlines() if l.startswith('.')}
        print(f'{b}, parts on the card: ' + ', '.join(f'{p} {size[".room_" + p]}' for p in PARTS))
    return outs['rev1']

def references(elf):
    """Functions as (section, name) and who refers to whom: {to: {from}}. From is None for a table."""
    names = {}; at = {}   # section -> [(start, end, name)]
    number = {m[1]: m[2] for m in re.finditer(r'^\s*\[\s*(\d+)\] (\S+)', tool('readelf', '-SW', elf), re.M)}
    for l in tool('readelf', '-sW', elf).splitlines():
        p = l.split()
        if len(p) < 8 or p[6] not in number: continue
        names[int(p[0][:-1])] = (number[p[6]], p[7])
        if p[3] == 'FUNC': at.setdefault(number[p[6]], []).append((int(p[1], 16) & ~1, int(p[1], 16) + int(p[2], 0), p[7]))
    for v in at.values(): v.sort()
    refs, section = {}, ''
    for l in tool('readelf', '-rW', elf).splitlines():
        if m := re.match(r"Relocation section '\.rela(\S+)'", l): section = m[1]; continue
        p = l.split()
        if len(p) < 5 or not re.fullmatch('[0-9a-f]{8}', p[0]) or section.startswith('.debug') or int(p[1], 16) >> 8 not in names: continue
        place, to = int(p[0], 16), names[int(p[1], 16) >> 8]
        if to[1].startswith('.L') or to[1] == to[0]:   # by its place, not by its name
            v = int(p[3], 16) + int(p[-1], 16); to = next(((to[0], n) for a, b, n in at.get(to[0], ()) if a <= v < b), to)
        me = next(((section, n) for a, b, n in at.get(section, ()) if a <= place < b), None)
        if me != to: refs.setdefault(to, set()).add(me)
    return refs

def check(elf):
    refs = references(elf); wrong = []
    part = lambda f: f[0][6:] if f[0].startswith('.room_') and f[0] != '.room_always' else None
    brings = {}
    for to, who in refs.items():
        if m := re.fullmatch(r'_Z\w*?roomBringILi(\d+)EEvv(\..*)?', to[1]):
            for f in who: brings.setdefault(f, set()).add(PARTS[int(m[1]) - 1])
    assert len(brings) > 10, 'no function brings a part: the names in the program changed'
    for p in PARTS[1:]:
        todo = [f for f in refs if part(f) == p]; seen = {f: None for f in todo}
        assert todo, 'nobody uses the part ' + p
        while todo:
            f = todo.pop()
            for g in refs.get(f, ()):
                if g in seen or (g and (part(g) == p or p in brings.get(g, ()))): continue
                if g and not part(g) and refs.get(g): seen[g] = f; todo.append(g); continue
                way, k = [g[1] if g else 'a table', f[1]], f
                while seen[k]: k = seen[k]; way.append(k[1])
                wrong.append(f'part {p}: ' + ' -> '.join(way))
    if wrong: sys.exit('STOP. These calls go into a part of the program that may not be there (Rooms.h: DOOR or InRoom):\n' + '\n'.join(sorted(wrong)))

if __name__ == '__main__': build(' '.join(a[3:] for a in sys.argv[1:] if a.startswith('-D=')))
