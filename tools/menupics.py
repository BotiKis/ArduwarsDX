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
