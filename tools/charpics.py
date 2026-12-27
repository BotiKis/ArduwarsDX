#!/usr/bin/env python3
# The characters' finished pictures (picker, VS screen, bands, the charge in the battle), as menupics.py. tools/standin/chars.xz holds them,
# made by spikes/characters/bake.py of the workspace. They hold the characters' names, skills and what these do.
import json, lzma, os
File = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/chars.xz')
def load(): head, data = lzma.decompress(open(File, 'rb').read()).split(b'\n', 1); return json.loads(head), data
def own(head, data):   # player 1's labels and what its ultimate does, as menupics.own. Pip's shirt has 2 there: it goes to the dark green 3
    from menupics import Mine
    shirt = bytes((3 if v & 15 == 2 else v & 15) | (3 if v >> 4 == 2 else v >> 4) << 4 for v in range(256)); at, data = head['at'], bytearray(data)
    def turn(a, n, how): data[a * 512:(a + n) * 512] = data[a * 512:(a + n) * 512].translate(how)
    turn(at['SkillLabel'], 194, Mine); turn(at['SignalLabel'], 194, Mine); turn(at['SignalLabel'] + 2 * 194, 194, Mine)
    turn(at['ExplainFace'] + 9, 6, shirt)
    for w in range(9): turn(at['ExplainFace'] + w * 9 + 6, 3, Mine)
    return bytes(data)
