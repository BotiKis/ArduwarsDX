#!/usr/bin/env python3
"""The nets of the screens that are made of finished pictures: the main menu with Pip's Handbook, the options and the results. walk() in Title.h goes through them.
Here are the rules of each screen: which picture follows which, and where every button leads. dxcard.py puts the nets into the card's data part.

A place is a run of pictures, 20 bytes: the first picture (blocks from BakeBlock on, 3 bytes) and how many (1 byte), where it goes on after the
last one, the ways of A, B, UP, DOWN, UP and DOWN at once (0: that button does nothing here, Beep: only its beep), the rows drawn, its colors,
flags (1: B comes before A when both are pressed in one picture, 2: LEFT and RIGHT are UP and DOWN). A way from Leave on leaves the screen with that number.
The options have 8 bytes behind a place for each of its pictures (optionLevels in Title.h): what the game draws over it and does with it.
A place's number is its distance from the nets' start in 4 bytes, a color set's number the same in 32 bytes.
The game reads the card's data 128 bytes at a time, a miss is one card block. So the places that follow each other lie in one read, and a place
that comes with new colors lies in the block of these colors: then a step costs the game no more reads than the code it had before.

build(menu, pics, back) -> the nets, the pictures that go `back` blocks behind BakeBlock, the constants for card.h
--test runs its own check."""
import struct, sys
Leave, Beep, Delete, Asking = 0x8000, 1, 79, 78
Still = 16   # Delete and Asking: no option has the number of their low 4 bits
A, B, U, D, UD = range(5)   # the ways of a place, in walk's order
Window, Block = 128, 512

class Net:
    def __init__(self): self.places = {}; self.sets = {}; self.size = 0
    def place(self, name, at, picture, count, colors, next, ways=None, rows=128, bFirst=False, sideways=False, more=b''):
        """at: where it lies. next and the ways: names of places, or numbers (Leave + n, Beep)"""
        assert name not in self.places and at % 4 == 0 and 0 < count < 256 and len(more) in (0, 8 * count), name
        size = 20 + len(more)
        assert at // Window == (at + size - 1) // Window, f'{name} is cut by a read'
        self.places[name] = dict(at=at, picture=picture, count=count, colors=colors, next=next, ways=ways or {}, rows=rows, flags=bFirst | sideways << 1, more=more)
        self.size = max(self.size, at + size)
        return at + size
    def colors(self, at, rgb):
        assert at % 32 == 0 and at // 32 < 256 and len(rgb) == 32
        self.sets[at // 32] = rgb
        self.size = max(self.size, at + 32)
        return at // 32
    def number(self, to):
        if isinstance(to, int): return to
        at = self.places[to]['at']; assert 8 <= at < Leave * 4, to   # 0 and 1 are no place
        return at // 4
    def data(self):
        out = bytearray(-(-self.size // Block) * Block); used = bytearray(len(out))
        def put(at, b):
            assert not any(used[at:at + len(b)]), f'two things at {at}'
            out[at:at + len(b)] = b; used[at:at + len(b)] = bytes([1]) * len(b)
        for n, rgb in self.sets.items(): put(n * 32, rgb)
        for name, p in self.places.items():
            assert p['colors'] in self.sets, name
            ways = [self.number(p['ways'].get(k, 0)) for k in range(5)]
            run = p['picture'] & 0xFFFFFF | p['count'] << 24
            put(p['at'], struct.pack('<IH5H3Bx', run, self.number(p['next']), *ways, p['rows'], p['colors'], p['flags']) + p['more'])
        return bytes(out)

def build(menu, pics, back):
    """menu, pics: tools/menupics.load(). back: where the new pictures will lie, in blocks from BakeBlock on"""
    N, bake = menu['numbers'], menu['bake']
    rgb = lambda n: pics[n * 32:n * 32 + 32]   # a color set as newColors read it
    film = lambda n: pics[(bake + n) * Block:(bake + n + 16) * Block]   # a whole picture, n blocks behind BakeBlock
    net = Net(); extra = bytearray()
    def again(pictures):   # these pictures once more, one behind the other: a run needs them in the order it shows them
        nonlocal extra
        at = back + len(extra) // Block
        for n in pictures: extra += film(n)
        return at

    # The main menu. An entry's film: 64 pictures round and round, 2 it goes with (DOWN), 2 (UP), 7 it comes with (DOWN), 7 (UP).
    # CONTINUE is only there with a saved battle. A step from an entry that is still coming or going starts from the one that was coming.
    # UP and DOWN in one picture: the entry goes upward and comes back from below (so the code did it).
    for saved in (0, 1):
        entries = [0, 1, 2, 3, 5, 4][0 if saved else 1:]   # from top to bottom: 5, the Handbook, is above the options
        step = lambda e, d: entries[(entries.index(e) + d) % len(entries)]
        for e in entries:
            at = e * Block + saved * Window
            first = N['MenuFilm'] + (saved * 6 + e) * 82 * 16
            colors = net.colors(e * Block + 2 * Window, rgb(e))
            name = lambda kind, e=e: f'menu{saved}{kind}{e}'
            def ways(to): return {B: f'book{saved}in' if to == 5 else Leave + to, A: Leave + 255, UD: name('X', to), U: name('GU', to), D: name('GD', to)}
            for kind, start, count, to, then in (('R', 0, 64, e, name('R')), ('CD', 68, 7, e, name('R')), ('CU', 75, 7, e, name('R')),
                                                 ('GD', 64, 2, step(e, 1), name('CD', step(e, 1))), ('GU', 66, 2, step(e, -1), name('CU', step(e, -1))),
                                                 ('X', 66, 2, e, name('CD'))):
                at = net.place(name(kind), at, first + start * 16, count, colors, then, ways(to), bFirst=True)

    # The results: Mira slides in under the heading. The first and the last step are whole pictures with the box, the steps between only the rows
    # above it. B or A leaves at any time.
    steps = N['MiraSteps']; assert steps >= 3
    for lost in (0, 1):
        at = 6 * Block + lost * Window
        first = menu['strips']['MiraStrip'] + lost * steps * 16 - bake   # from BakeBlock on: they lie in front of it
        colors = net.colors(6 * Block + 2 * Window + lost * 32, rgb(N['ColorsLost' if lost else 'ColorsWon']))
        out = {A: Leave, B: Leave}
        at = net.place(f'result{lost}a', at, first + (steps - 1) * 16, 1, colors, f'result{lost}b', out, bFirst=True)
        at = net.place(f'result{lost}b', at, again(first + s * 16 for s in range(steps - 2, 0, -1)), steps - 2, colors, f'result{lost}c', out, rows=60, bFirst=True)
        net.place(f'result{lost}c', at, first, 1, colors, f'result{lost}c', out, bFirst=True)

    # The options (spikes/mainmenu/bakeoptions.py of the workspace made the pictures, in this order): every option at rest, NO and YES of
    # DELETE SAVE?, the panel comes in (8), it goes from every option (5 each), the way to every option with DOWN and with UP (8 each), the main
    # menu slides out (8, without and with a saved battle). The last two options are DELETE SAVE and CREDITS, the first 5 have a value that LEFT and RIGHT change.
    count = N['OptionCount']; last = count - 2; credit = count - 1   # last: DELETE SAVE
    Ask = count; In = Ask + 2; Out = In + 8; Way = Out + count * 5; Slide = Way + count * 16
    panel = net.colors(9 * Block + 2 * Window, rgb(N['ColorsOptions']))
    def more(pictures, row):   # 8 bytes a picture: the values' places, dx, the first row, and the lit option, + Still when LEFT and RIGHT change nothing while it shows
        o = (bake + N['OptionPlaces']) * Block
        return b''.join(pics[o + n * 8:o + n * 8 + 7] + bytes([row]) for n in pictures)
    wipe, plate = (net.colors(5 * Block + 2 * Window + 32 + i * 32, rgb(N['ColorsCredits'] + i)) for i in (0, 1))
    at = 10 * Block   # the places from here on come with the panel's colors
    for saved in (0, 1):
        name = lambda kind, s=saved: f'option{s}{kind}'
        slide = net.colors((7 + saved) * Block + 2 * Window, rgb(N['ColorsSlide'] + saved))
        coming = [Slide + saved * 8 + t for t in range(8)]
        net.place(name('slide'), (7 + saved) * Block, N['OptionFilm'] + coming[0] * 16, 8, slide, name('in'), more=more(coming, Still))
        net.place(name('back'), (7 + saved) * Block + Window, again(N['OptionFilm'] + n * 16 for n in coming[::-1]), 8, slide, Leave, more=more(coming[::-1], Still))
        def ways(r, s=saved): return {A: f'option{s}out{r}', B: f'option{s}ask0' if r == last else f'option{s}credits' if r == credit else 0, UD: Beep, U: f'option{s}up{(r - 1) % count}', D: f'option{s}down{(r + 1) % count}'}
        net.place(name('in'), 9 * Block + saved * Window, N['OptionFilm'] + In * 16, 8, panel, name('rest0'), more=more(range(In, In + 8), Still))   # what is pressed while the panel comes in does not count
        for r in [*range(last), credit, last]:
            if r == last or (at + 28 - 1) // Window != at // Window: at = -(-at // Window) * Window
            at = net.place(name(f'rest{r}'), at, N['OptionFilm'] + r * 16, 1, panel, name(f'rest{r}'), ways(r), more=more([r], r))
        for k in (0, 1):   # NO, YES
            yes = name('deleted') if k else name(f'rest{last}')
            at = net.place(name(f'ask{k}'), at, N['OptionFilm'] + (Ask + k) * 16, 1, panel, name(f'ask{k}'),
                           {B: yes, A: name(f'rest{last}'), UD: Beep, U: name(f'ask{1 - k}'), D: name(f'ask{1 - k}')}, bFirst=True, more=more([Ask + k], Asking))
        # after YES no battle is saved: on in the net without one. The place lies here, in the read of YES: the game saves without reading the card first
        at = net.place(name('deleted'), at, N['OptionFilm'] + last * 16, 1, panel, f'option0rest{last}', ways(last, 0), more=more([last], Delete))
        assert net.places[name('deleted')]['at'] // Window == net.places[name('ask1')]['at'] // Window
        for r in range(count):
            for d, way in enumerate(('down', 'up')):
                at = -(-at // Window) * Window
                p = [Way + r * 16 + d * 8 + t for t in range(8)]
                at = net.place(name(f'{way}{r}'), at, N['OptionFilm'] + p[0] * 16, 8, panel, name(f'rest{r}'), ways(r), more=more(p, r))
        for r in range(count):
            if (at + 60 - 1) // Window != at // Window: at = -(-at // Window) * Window
            p = [Out + r * 5 + t for t in range(5)]
            at = net.place(name(f'out{r}'), at, N['OptionFilm'] + p[0] * 16, 5, panel, name('back'), more=more(p, r + Still))
        at = -(-at // Window) * Window
        # The credits (spikes/credits-menu/bakecredits.py): the way to the type plate, then its pictures, the last one stays. A and B go back, but not on the way.
        # The game draws nothing over them: 8 bytes a picture that say so, 13 pictures a read at most.
        none = lambda n: (bytes([128] * 5 + [0, 0]) + bytes([Still])) * n
        film_, n = N['CreditsFilm'], N['CreditsPlate']; out = {A: name('creditsOut'), B: name('creditsOut')}
        net.place(name('credits'), at, film_, N['CreditsIn'], wipe, name('plate0'), more=none(N['CreditsIn'])); at += Window
        for t in range(0, n, 13):
            k = min(13, n - t); net.place(name(f'plate{t}'), at, film_ + (N['CreditsIn'] + t) * 16, k, plate, name(f'plate{t + 13}' if t + k < n else 'plateRest'), out, more=none(k)); at += Window
        net.place(name('plateRest'), at, film_ + (N['CreditsIn'] + n - 1) * 16, 1, plate, name('plateRest'), out, more=none(1)); at += Window
        net.place(name('creditsOut'), at, film_ + (N['CreditsIn'] + n) * 16, N['CreditsOut'], wipe, name(f'rest{credit}'), more=none(N['CreditsOut'])); at += Window
    # Pip's Handbook (spikes/handbook/bakebook.py), in the main menu's net: the menu slides out to the contents. UP and DOWN go round the topics, B opens
    # one, its slice becomes the head of its page. There B, DOWN and RIGHT turn to the next page, UP and LEFT back, A closes it: the contents stand at its topic.
    # A in the contents: they go dark, then the menu comes back. No code of its own.
    book, many, move, turn = N['BookFilm'], N['BookTopics'], N['BookMove'], N['BookTurn']; paper = net.colors(4 * Block + 3 * Window, rgb(N['ColorsBook'] + 4))
    for saved in (0, 1):
        name = lambda kind, s=saved: f'book{s}{kind}'
        for k, (kind, next) in enumerate((('in', name('list0')), ('back', f'menu{saved}R5'))):   # each in the block of its colors
            n = k * 2 + saved; slide = net.colors(n * Block + 3 * Window, rgb(N['ColorsBook'] + n))
            net.place(name(kind), n * Block + 3 * Window + 32, book + n * 8 * 16, 8, slide, next)
        def topics(p, s=saved): return {A: f'book{s}out{p}', B: f'book{s}open{p}', U: f'book{s}up{p}', D: f'book{s}down{p}', UD: 0}
        def ways(p, s=saved): return {A: f'book{s}close{p}', B: f'book{s}next{p}' if p < many - 1 else f'book{s}close{p}', U: f'book{s}prev{p}' if p else 0, D: f'book{s}next{p}' if p < many - 1 else 0, UD: 0}
        for p in range(many):
            down, up, first = (p + 1) % many, (p - 1) % many, 32 + many * 2   # behind the slides, the contents and the pages at rest
            for kind, picture, count, next, to in (('list', 32 + p, 1, f'list{p}', topics(p)), ('down', first + p * move, move, f'list{down}', topics(down)), ('up', first + (many + p) * move, move, f'list{up}', topics(up)),
                                                   ('open', first + many * 2 * move + p * turn, turn, f'rest{p}', ways(p)), ('rest', 32 + many + p, 1, f'rest{p}', ways(p)),
                                                   ('close', first + many * 2 * move + (many + p) * turn, turn, f'list{p}', topics(p)), ('out', first + many * 2 * move + (many * 2 + p) * turn, turn, 'back', None),
                                                   ('next', first + many * 2 * move + (many * 3 + p) * turn, turn, f'rest{down}', ways(down)), ('prev', first + many * 2 * move + (many * 4 + p) * turn, turn, f'rest{up}', ways(up))):
                if kind == 'next' and p == many - 1 or kind == 'prev' and not p: continue   # nothing before the first page and behind the last one
                if (at + 20 - 1) // Window != at // Window: at = -(-at // Window) * Window
                at = net.place(name(f'{kind}{p}'), at, book + picture * 16, count, paper, name(next), to, sideways=True)
    consts = dict(MenuEach=Block // 4, MenuSaved=Window // 4, ResultNet=6 * Block // 4, ResultLost=Window // 4, OptionNet=7 * Block // 4, OptionSaved=Block // 4, OptionDelete=Delete, OptionAsking=Asking)
    return net, bytes(extra), consts

def test():
    """The menus' pictures as they lie in tools/standin: the nets hold together, and a few walks end where the game's old code ended."""
    import menupics
    menu, pics = menupics.load()
    net, extra, consts = build(menu, pics, 1000000)
    data = net.data()
    assert len(extra) % (16 * Block) == 0 and len(data) % Block == 0 and len(data) // 32 >= max(net.sets)
    at = {p['at'] // 4: name for name, p in net.places.items()}
    for name, p in net.places.items():
        for to in [p['next']] + list(p['ways'].values()):
            n = net.number(to)
            assert n in at or n >= Leave or n in (0, Beep) and to is not p['next'], (name, to)
    def walk(start, keys):   # keys: one way a picture, None for none -> the place after them, or the number it left with
        name, t = at[start], 0
        for k in keys:
            p = net.places[name]; to = name
            t += 1
            if t == p['count']: t = 0; to = p['next']
            w = p['ways'].get(k, 0) if k is not None else 0
            if w and w != Beep: to = w; t = 0
            if isinstance(to, int): return to - Leave
            if to != name: t = 0
            name = to
        return name, t
    quiet = [None] * 200
    assert walk(consts['MenuEach'], [B]) == 1 and walk(consts['MenuEach'] * 4 + consts['MenuSaved'], [None] * 70 + [A]) == 255
    assert walk(consts['MenuEach'], [U] + quiet[:9]) == ('menu0R4', 0), 'UP from STORY without a save: OPTIONS'
    assert walk(consts['MenuEach'] + consts['MenuSaved'], [U, B]) == 0, 'with a save: CONTINUE, at once'
    assert walk(consts['MenuEach'] * 4, [D, D, D] + quiet[:9]) == ('menu0R3', 0), 'a step from an entry that is still coming'
    assert walk(consts['MenuEach'] * 2, [UD, None, None]) == ('menu0CD2', 0)
    assert walk(consts['ResultNet'], quiet[:14]) == ('result0c', 0) and walk(consts['ResultNet'] + consts['ResultLost'], quiet[:5] + [B]) == 0
    book = consts['MenuEach'] * 5; last = menu['numbers']['BookTopics'] - 1; turn, move = quiet[:menu['numbers']['BookTurn']], quiet[:menu['numbers']['BookMove']]
    assert walk(consts['MenuEach'] * 4, [U] + quiet[:9]) == ('menu0R5', 0) and walk(consts['MenuEach'] * 3, [D] + quiet[:9]) == ('menu0R5', 0), 'the Handbook is above the options'
    for s in (0, 1):
        b = book + s * consts['MenuSaved']; into = [B] + quiet[:8]
        assert walk(b, into) == (f'book{s}list0', 0) == walk(b, into + [UD]) == walk(b, into + ([D] + move) * (last + 1)) == walk(b, into + [U] + move + [D] + move), 'round the contents'
        assert walk(b, into + ([D] + move) * 3 + [B] + turn) == (f'book{s}rest3', 0) == walk(b, into + [B] + turn + ([B] + turn) * 3) and walk(b, into + ([D] + move) * 3 + [B] + turn + [A] + turn) == (f'book{s}list3', 0), 'a topic and back'
        assert walk(b, into + [B] + turn + ([D] + turn) * (last + 2)) == (f'book{s}rest{last}', 0) and walk(b, into + [B] + turn + ([B] + turn) * (last + 1)) == (f'book{s}list{last}', 0) and walk(b, into + [B] + turn + [U]) == (f'book{s}rest0', 0), 'the ends'
        assert walk(b, into + [D] + move + [A] + turn + quiet[:8]) == (f'menu{s}R5', 0), 'out of the Handbook'
    o = consts['OptionNet']
    assert walk(o, quiet[:16]) == ('option0rest0', 0) and walk(o, quiet[:17] + [U, UD] + quiet[:7]) == ('option0rest6', 0)
    assert walk(o + consts['OptionSaved'], quiet[:17] + [U] + quiet[:9] + [U, B, D, B, None]) == (f"option0rest{menu['numbers']['OptionCount'] - 2}", 0), 'YES: on without a saved battle'
    assert walk(o + consts['OptionSaved'], quiet[:17] + [U] + quiet[:9] + [U, B, B, A] + quiet[:12]) == ('option1back', 7)
    assert walk(o, quiet[:17] + [A] + quiet[:13]) == 0
    for s in (0, 1):
        c = [None] * 17 + [U] + quiet[:9] + [B]; start = o + s * consts['OptionSaved']
        assert walk(start, c + quiet[:100]) == (f'option{s}plateRest', 0) and walk(start, c + quiet[:12] + [A] + quiet[:9]) == (f'option{s}rest6', 0) == walk(start, c + quiet[:100] + [B] + quiet[:9]), 'the credits'
    print(f'nets ok: {len(net.places)} places, {len(net.sets)} color sets, {len(data)} bytes, {len(extra) // (16 * Block)} pictures once more')

if __name__ == '__main__':
    if '--test' in sys.argv: test()
    else: print(__doc__)
