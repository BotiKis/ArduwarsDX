#!/usr/bin/env python3
# The characters' finished pictures (picker, VS screen, bands, the charge in the battle), as menupics.py. tools/standin/chars.xz holds them,
# made by spikes/characters/bake.py of the workspace. They hold the characters' names, skills and what these do.
import json, lzma, os
File = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'standin/chars.xz')
def load(): head, data = lzma.decompress(open(File, 'rb').read()).split(b'\n', 1); return json.loads(head), data
