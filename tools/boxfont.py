# The game's letters and icons, from tools/standin/boxfont.png (cells of 10x10, 16 a row) to card data, and capitals to small letters. dxcard.py uses it.
# Cells 32-126 the letters, 128-222 the same in bold, from 224 on the icons (9x9), from 240 on the small digits 1-9 of the health badge.
# A glyph: 16 bytes, how far the next one is, then 9 rows of 8 pixels. Glyphs 224-232 are the small digits.
# An icon is two glyphs, numbers 2 * i + 2 and 2 * i + 3: its first 8 columns and the ninth.
import os, re
from PIL import Image
Icons = 'attack capture skip load unload fortify move back no yes give shop'.split()
SmallDigits = 224
def cell(im, n): return [[im.getpixel((n % 16 * 10 + x, n // 16 * 10 + y))[3] > 127 for x in range(10)] for y in range(9)]
def glyph(rows, wide): return bytes([wide]) + bytes(sum(b << x for x, b in enumerate(r[:8])) for r in rows) + bytes(6)
def data():
    im = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/boxfont.png')).convert('RGBA'); out = bytearray(240 * 16)
    for c in list(range(32, 224)) + list(range(240, 249)):
        rows = cell(im, c); ink = [x for r in rows for x, b in enumerate(r) if b]
        assert not ink or max(ink) < 8, f'letter {c} is too wide'
        n = c if c < 224 else c - 240 + SmallDigits
        out[n * 16:n * 16 + 16] = glyph(rows, max(ink) + 2 if ink else 3)
    for i in range(len(Icons)):
        rows = cell(im, 224 + i); out[i * 32 + 32:i * 32 + 48] = glyph(rows, 8); out[i * 32 + 48:i * 32 + 64] = glyph([r[8:] for r in rows], 5)
    return bytes(out)
Data = data()
def check(t):   # every letter has a picture
    bad = [c for c in t if c not in ' \n\0' and ord(c) > 31 and not any(Data[ord(c) * 16 + 1:ord(c) * 16 + 10])]
    assert not bad, f'the font has no {bad}: {t!r}'
    return t
def width(t): return sum(Data[ord(c) * 16] for c in t)   # with the free column after the last letter
def picture(t, w, h, x, y):   # a text in white on a black strip
    im = Image.new('RGBA', (w, h), (0, 0, 0, 255))
    for c in t:
        g = Data[ord(c) * 16:ord(c) * 16 + 10]
        for j, r in enumerate(g[1:]):
            for i in range(8):
                if r >> i & 1: im.putpixel((x + i, y + j), (255, 255, 255, 255))
        x += g[0]
    return im
def bold(t): return ''.join(chr(ord(c) + 96) for c in t)
def text(t):   # {name} to its two glyphs
    for i, n in enumerate(Icons): t = t.replace('{%s}' % n, chr(i * 2 + 2) + chr(i * 2 + 3))
    return check(t)

# The story and the maps are written in capitals. Names keep theirs, words with digits stay as they are.
Names = {w.upper(): w for w in ('Mira Pip Branka Vree Nil Noll Orm Sable Tomas Kavosk Aldren Varenza Zerakh Arduwars Arduboy ArduboyG Ardens CHGame Claude Boti Kis Pharap Bitb4nger '
    'Peter Brown TiberiusBrown MrBlinky Bamboozle Hellraider Mori8 Smackcakes Smackcakes2 Tst5383 Wyj_0081 Bateske HQ AI AWBW FX DX KB I').split()}
Skills = 'Never give up|Spare parts|Fair fight|Funnel funds|is Gray fog|Patch up|Pick Ultimate|Signal|OK'.split('|')   # as the game's strips write them
Little = 'a an and at by for in of on the to with'.split()
Word = re.compile(r"[A-Z0-9_']+")
def word(w): return Names.get(w) or (w if re.search(r'\d', w) else None)
def say(t):   # sentences
    out, last = '', 0
    for m in Word.finditer(t):
        out += t[last:m.start()]; start = not out.strip() or re.search(r'(?<!\.\.)[.!?]\s*$', out)
        w = m[0]; out += word(w) or (w.capitalize() if start else w.lower()); last = m.end()
    out += t[last:]
    for n in Skills: out = re.sub(rf'\b{n}\b', n, out, flags=re.I)
    return check(out.replace('buttons, a and', 'buttons, A and').replace('and b.', 'and B.').replace('Press b ', 'Press B ').replace('duke Orm', 'Duke Orm'))
def title(t):   # names of maps, missions and people
    return check(Word.sub(lambda m: word(m[0]) or (m[0].lower() if m.start() and m[0].lower() in Little else m[0].capitalize()), t))
def lines(t, wide):   # words into lines of so many pixels
    out, line = [], ''
    for w in t.split():
        assert width(w) <= wide, f'the word {w} is too long'
        if line and width(line + ' ' + w) > wide: out.append(line); line = w
        else: line = f'{line} {w}' if line else w
    return out + [line] if line else out
def center(t, wide): return ' ' * (max(0, wide - width(t)) // 2 // width(' ')) + t
if __name__ == '__main__':
    assert len(Data) == 3840 and Data[65 * 16] == 5 and text('{attack}A') == '\2\3A' and width('A 1') == 5 + 3 + 3
    assert say('DUKE ORM. HQ FALLS, I GO... NO! SO') == 'Duke Orm. HQ falls, I go... no! So' and title('ISLE OF THE KIS') == 'Isle of the Kis' and lines('AA AA A', 23) == ['AA AA', 'A']
    assert say('MY SKILL IS FAIR FIGHT. A GRAY FOG ROSE. OK! BUT SIGNAL') == 'My skill is Fair fight. A gray fog rose. OK! But Signal'
    print('boxfont: test ok')
