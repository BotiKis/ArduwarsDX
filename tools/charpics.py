#!/usr/bin/env python3
# The characters' finished pictures (picker, VS screen, bands, the charge in the battle), as menupics.py. tools/standin/chars.xz holds them,
# made by spikes/characters/bake.py of the workspace. They hold the characters' names, skills and what these do.
import json, lzma, os
File = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/chars.xz')
def load(): head, data = lzma.decompress(open(File, 'rb').read()).split(b'\n', 1); return json.loads(head), data
def gray(s): r = lambda v: (v >> 11 << 3, (v >> 5 & 63) << 2, (v & 31) << 3); return min((8, 10, 11, 12, 15), key=lambda i: sum((a - b) ** 2 for a, b in zip(r(s[i]), (0x44, 0x44, 0x66))))   # which of a character's own colors is nearest to the dark gray of the bar's empty steps
def own(head, data):   # player 1's labels and what its ultimate does, as menupics.own. Pip's shirt has 2 there: it goes to the dark green 3
    from menupics import Mine
    shirt = bytes((3 if v & 15 == 2 else v & 15) | (3 if v >> 4 == 2 else v >> 4) << 4 for v in range(256)); at, data = head['at'], bytearray(data)
    def turn(a, n, how): data[a * 512:(a + n) * 512] = data[a * 512:(a + n) * 512].translate(how)
    turn(at['SkillLabel'], 194, Mine); turn(at['SignalLabel'], 194, Mine); turn(at['SignalLabel'] + 2 * 194, 194, Mine)
    turn(at['ExplainFace'] + 9, 6, shirt)
    for w in range(9): turn(at['ExplainFace'] + w * 9 + 6, 3, Mine)
    for w in range(9):   # player 1's ultimate: that gray is 8, as on the map (explain in dxcard.leadSets)
        k = gray([int.from_bytes(data[w * 32 + i:w * 32 + i + 2], 'little') for i in range(0, 32, 2)]); to = {8: k, k: 8}
        turn(at['ExplainFace'] + w * 9, 9, bytes(to.get(v & 15, v & 15) | to.get(v >> 4, v >> 4) << 4 for v in range(256)))
    return bytes(data)
