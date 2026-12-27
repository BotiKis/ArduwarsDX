#!/usr/bin/env python3
# The button prompts at the end of a battle, in the enemy's fast turn, on the story map and before the hack: the round B and what it does, on a white strip in the lower right corner.
# Same look as the attack view's and the charge's hints (finished in tools/standin). dxcard.py puts them on the card, the words come from loca.txt.
import boxfont
Clear, Black, White, Loop = 13, 0, 9, 64
Words = [('LOCA_promptNext', 11), ('LOCA_promptStart', 10), ('LOCA_promptReplay', 10), ('LOCA_promptSkip', 15), ('LOCA_promptSkip', 1), ('LOCA_promptNext', 6)]   # and the accent in the 16 colors of their screen: in the battle player 1's character, the story's green, on the map the computer's character (Sable: gray), in the battle player 2's
Lines = (1, 65, 34, 4, 1), (3, 7, 22, 2, 1), (5, 13, 14, 2, 2), (7, 95, 22, 2, 1), (9, 97, 34, 2, 1), (11, 63, 14, 2, 1), (13, 104, 22, 2, 1), (15, 99, 14, 2, 2)   # the moving lines: row, start, length, speed, height
def strip(word, accent, t):   # rows 112 to 127 in step t: 2 blocks of 10 rows, columns 32 to 127
    p = [[Clear] * 128 for _ in range(16)]; w = boxfont.width(boxfont.bold(word)) - 1; d = 114 - w; assert d > 52, f'{word} is too long'
    def rect(x, y, n, h, c):
        for r in p[y:y + h]: r[x:x + n] = [c] * len(r[x:x + n])
    def text(x, y, s, c):
        for ch in boxfont.bold(s):
            g = boxfont.Data[ord(ch) * 16:ord(ch) * 16 + 10]
            for j, r in enumerate(g[1:]):
                for i in range(8):
                    if r >> i & 1 and y + j < 16: p[y + j][x + i] = c
            x += g[0]
    for j in range(-1, 15):
        x = d - 15 + (14 - max(j, 0)) * 5 // 14; rect(x - 1, j + 1, 128, 1, Black)
        if j >= 0: rect(x, j + 1, 5, 1, accent); rect(x + 5, j + 1, 128, 1, White)
    for a, start, n, speed, h in Lines:
        for y in range(a, min(a + h, 15)):
            for k in range(n):
                x = (start + k - t * speed) & 127
                if x >= d - 10 and p[y + 1][x] == White: p[y + 1][x] = accent
    rect(d + 5, 4, w + 6, 9, White)
    for j in range(-5, 6):
        for i in range(-5, 6):
            if i * i + j * j <= 29: p[8 + j][d + i] = Black
    text(d - 2, 5, 'B', White); text(d + 8, 5, word, Black)
    rows = [bytes(a | b << 4 for a, b in zip(r[32::2], r[33::2])) for r in p]
    return b''.join(b''.join(rows[j:j + 10]).ljust(512, b'\xdd') for j in (0, 10))
def bars(missions):   # the white bar on the story map: number, name, goal. missions: story.parse. 36 rows from row 85 on, 5 blocks of 8 rows each
    out = b''
    for n, m in enumerate(missions):
        p = [[Black] * 128 for _ in range(40)]; name, goal, no = boxfont.bold(boxfont.title(m['name'])), boxfont.say(m['goalText']), boxfont.bold(str(n + 1))
        assert boxfont.width(name) < 92 and boxfont.width(goal) < 97, f'mission {n + 1}: too long for the bar'
        def text(x, y, s, size=1):
            for ch in s:
                g = boxfont.Data[ord(ch) * 16:ord(ch) * 16 + 10]
                for j in range(9 * size):
                    for i in range(8 * size):
                        if g[1 + j // size] >> i // size & 1: p[y + j][x + i] = Black
                x += g[0] * size
        for j in range(34): x = 24 + (33 - j) * 5 // 14; p[j + 1] = [10] * x + [White] * (128 - x)   # 10: the prompt's green
        text(14 - boxfont.width(no), 11, no, 2); text(36, 5, name); text(32, 16, goal)
        out += b''.join(bytes(a | b << 4 for a, b in zip(r[::2], r[1::2])) for r in p)
    return out
def data(texts): return b''.join(strip(texts[n], c, t) for n, c in Words for t in range(Loop))
if __name__ == '__main__':   # the same bytes as the finished hints Charge and Hold! of the charge game (commit 7faedbf)
    import zlib
    assert zlib.crc32(b''.join(strip(w, 4, t) for w in ('Charge', 'Hold!') for t in range(Loop))) == 2756184821
    print('prompts: test ok')
