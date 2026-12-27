#!/usr/bin/env python3
# The menus' finished pictures: every strip with its word and moving lines, the bands, the shop's panels, the main menu, the map picker, the results.
# tools/standin/menus.xz holds them, made by spikes/boxes/newcard.py of the workspace (about 20 s), then spikes/mainmenu/bakemenu.py for the main menu. They hold texts, prices, unit values and the maps'
# names: when one of those changes, dxcard.py says so and both must run again.
import json, lzma, os, re
Here = os.path.dirname(os.path.abspath(__file__)); File = os.path.join(Here, 'standin/menus.xz')
IndexBlocks = 256
Words = 'player1 player2 yourTurn enemyTurn you enemy ai day price armyFull workshop airport shipyard no yes endTurn back giveUp start quitToMenu unitsLeft quitMenuAsk giveUpBattle giveUpMission captured ambush attack capture moveOrder skipTurn load unload fortify return'.split()
def source(texts, maps):   # all that is written in the pictures. texts: dxcard.texts(), maps: the picker's names
    out, name = {}, None
    for n, t in texts:
        name = n or name
        if name == 'LOCA_kinds' or n and n[5:] in Words: out[name] = out.get(name, '') + t + '|'
    rules = open(os.path.join(Here, '../ArduwarsDX/Rules.h')).read()
    for t in ('unitPrice', 'unitMove', 'unitStats'): out[t] = re.sub(r'//.*|\s', '', re.search(rf'const uint8_t {t}\[.*?}};', rules, re.S)[0])
    return {**out, 'maps': maps}
def save(head, data): open(File, 'wb').write(lzma.compress(json.dumps(head).encode() + b'\n' + data, preset=6))
def load(): head, data = lzma.decompress(open(File, 'rb').read()).split(b'\n', 1); return json.loads(head), data
# Player 1's menus, messages and prompts in a match have the color of its units' marks, number 2: its character's (user, 2026-12-27). The baker draws them in 14, which stays light blue.
Mine = bytes((2 if v & 15 == 14 else v & 15) | (2 if v >> 4 == 14 else v >> 4) << 4 for v in range(256))
def own(head, data):   # -> the pictures so, and NO and YES as they were: the main menu asks with them, there 14 is the entry's color
    faces = head['numbers']['ColorsFace']; assert not any(faces <= v < faces + 7 for k, v in head['numbers'].items() if k.startswith('Colors') and k != 'ColorsFace'), 'the turn bands\' colors are painted over'
    n, data = head['numbers'], bytearray(data); at = lambda i: (head['bake'] + i) * 512
    answers = b''.join(bytes(data[at(head['texts'][t]):at(head['texts'][t] + 194)]) for t in ('LOCA_no', 'LOCA_yes'))
    kinds = (n['NearStamp'] - n['ShopStamp']) // 1920
    for a, b in [(n['LabelStamp'], n['LabelStamp'] + n['LabelLook']), (n['HintStamp'], n['ShopStamp']), (n['DialStamp'], n['TagStamp']), (n['BandFilm'], n['ResultFilm'])] + [(n['ShopStamp'] + k * 1920, n['ShopStamp'] + k * 1920 + 960) for k in range(kinds)]:
        data[at(a):at(b)] = data[at(a):at(b)].translate(Mine)
    return bytes(data), answers
