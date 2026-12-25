#!/usr/bin/env python3
# The switches of unfinished features (ArduwarsDX/Features.h) for the tools: features.on('Name'). `features.py DIR` writes this game's switches into the copy DIR, all on (play.sh all).
import os, re, sys
Line = re.compile(r'^(constexpr bool (\w+) = )(true|false);', re.M)
def path(game): return os.path.join(game, 'ArduwarsDX/Features.h')
def on(name, game=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')):
    return {m[2]: m[3] == 'true' for m in Line.finditer(open(path(game)).read())}[name]   # an unknown name stops the build
def script(text, isOn=on):   # story.txt with the lines of the features that are on: #NAME+ LINE, and #NAME- over a line that goes. The number of lines stays
    out, gone = [], False
    for l in text.split('\n'):
        m = re.match(r'#([A-Za-z]\w*)([+-])(?: (.*))?$', l); use = bool(m) and isOn(m[1])
        out.append('' if gone else m[3] or '' if use and m[2] == '+' else l)
        gone = use and m[2] == '-'
    return '\n'.join(out)
def allOn(copy, game=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')):
    text = open(path(game)).read(); new = Line.sub(r'\1true;', text); there = os.path.exists(path(copy)) and open(path(copy)).read()
    if new != there: open(path(copy), 'w').write(new)   # untouched when nothing changed: a newer file makes the card file again
    return [m[2] for m in Line.finditer(text) if m[3] == 'false']
if __name__ == '__main__':
    t = 'A\n#X+ B: HI\n#X-\nC\nD'; assert script(t, lambda n: True) == 'A\nB: HI\n#X-\n\nD' and script(t, lambda n: False) == t
    print('switched on: ' + (', '.join(allOn(sys.argv[1])) or 'nothing, no feature is off'))
