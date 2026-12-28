#!/usr/bin/env python3
# What the leaders say during a battle (Assets/Story/talk.txt), as finished pictures for Leads.h. dxcard.py uses it. `talk.py --test` is its check.
# TalkFilm: for each character, moment and line the box at the bottom, BoxRows rows as wide as the screen (5 blocks).
# TalkFace: for each character, moment and side a stamp of FaceRows rows (10 blocks): the leader on the box and the name, on the left for player 1, on the right for player 2.
# Both in the colors of the character's band (ColorsBand). 13 is see-through in a stamp, 2, 7 and 13 get their colors from others there.
import functools, os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import boxfont
Root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
Cast = 'MIRA PIP BRANKA VREE NIL+NOLL ORM SABLE TOMAS WICKET'.split()   # as in Match.h
Moments = ['LOST', 'ULTIMATE', 'DANGER']   # as in Leads.h
Faces = ['NORMAL', 'EXCITED', 'ATTACK', 'SAD']
Count, Clear, Light, Pip = 6, 13, 14, 1
BoxTop, BoxRows, FaceTop, FaceRows = 92, 36, 12, 94   # the face stands on the box, the name is in its first row

def parse(text):   # -> for each character and moment (face, [the lines, each its rows])
    out, who, moment = {}, None, None
    for n, raw in enumerate(text.split('\n'), 1):
        l = raw.split('#')[0].strip(); words = l.split()
        if not l: continue
        if l in Cast: who, moment = Cast.index(l), None
        elif len(words) == 2 and words[0] in Moments and words[1] in Faces: moment = Moments.index(words[0]); out[who, moment] = (Faces.index(words[1]), [])
        else:
            assert who is not None and moment is not None, f'talk.txt line {n}: a line before its character and moment'
            rows = boxfont.lines(boxfont.say(l), 109); assert len(rows) <= 2, f'talk.txt line {n}: too long, {rows}'
            out[who, moment][1].append(rows)
    for w in range(len(Cast)):
        for m in range(3): assert (w, m) in out and len(out[w, m][1]) == Count, f'talk.txt: {Cast[w]} needs {Count} lines for {Moments[m]}'
    return out

def write(rows, x, y, t, c):
    for ch in t:
        g = boxfont.Data[ord(ch) * 16:ord(ch) * 16 + 10]
        for j, r in enumerate(g[1:]):
            for i in range(8):
                if r >> i & 1: rows[y + j][x + i] = c
        x += g[0]
def packed(rows, perBlock):
    raw = [bytes(a | b << 4 for a, b in zip(r[::2], r[1::2])) for r in rows]
    return b''.join(b''.join(raw[i:i + perBlock]).ljust(512, b'\xdd' if perBlock == 10 else b'\0') for i in range(0, len(raw), perBlock))
def box(lines):
    rows = [[0] * 128 for _ in range(BoxRows)]; rows[0] = [Light] * 128
    for i, t in enumerate(lines): write(rows, 4, 14 + i * 11, t, 9)
    return packed(rows, 8)
def picture(who, face):
    im = Image.open(os.path.join(Root, 'Assets/GamespritesColor/story', 'portraitWicket_56x80.png' if who == 8 else 'portraits_56x80.png')).convert('RGBA')
    x, y = ((face > 0) * 56, 0) if who == 8 else (face * 56, who * 80)   # Wicket has two faces
    return im.crop((x, y, x + 56, y + 80))
def stand(who, face, side, colors):   # colors: the band's 16, as (r, g, b)
    use = [i for i in range(16) if i not in (7, 13) and (i != 2 or who == Pip)]
    near = functools.cache(lambda p: min(use, key=lambda i: sum(w * (a - b) ** 2 for w, a, b in zip((3, 6, 2), p, colors[i]))))
    im = picture(who, face); im = im.transpose(Image.FLIP_LEFT_RIGHT) if side else im; px = im.load()
    rows = [[Clear] * 96 for _ in range(FaceRows)]
    for y in range(80):
        for x in range(56):
            if px[x, y][3] > 127: rows[y][x + side * 40] = near(px[x, y][:3])
    name = boxfont.bold('Nil and Noll' if who == 4 else boxfont.title(Cast[who])); write(rows, 92 - boxfont.width(name) + 1 if side else 4, BoxTop - FaceTop + 3, name, Light)
    return packed(rows, 10)
def data(bands):   # bands: the 9 characters' colors, 16 bits each -> TalkFilm, TalkFace
    said = parse(open(os.path.join(Root, 'Assets/Story/talk.txt')).read())
    rgb = [[((v >> 11) << 3, (v >> 5 & 63) << 2, (v & 31) << 3) for v in s] for s in bands]
    films = b''.join(box(l) for w in range(9) for m in range(3) for l in said[w, m][1])
    return films, b''.join(stand(w, said[w, m][0], side, rgb[w]) for w in range(9) for m in range(3) for side in (0, 1))
def test():
    films, faces = data([[i * 0x1111 for i in range(16)]] * 9)
    assert len(films) == 162 * 5 * 512 and len(faces) == 54 * 10 * 512
    for bad in ('LINE FIRST', 'MIRA\nLOST SAD\nONE LINE ONLY'):
        try: parse(bad)
        except AssertionError: continue
        raise SystemExit('talk.py took ' + bad)
    print('talk: test ok')
if __name__ == '__main__': test()
