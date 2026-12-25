#!/usr/bin/env python3
# The switches of unfinished features (ArduwarsDX/Features.h) for the tools: features.on('Name'). `features.py DIR` turns all on in the copy DIR (play.sh all).
import os, re, sys
Line = re.compile(r'^(constexpr bool (\w+) = )(true|false);', re.M)
def path(game): return os.path.join(game, 'ArduwarsDX/Features.h')
def on(name, game=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')):
    return {m[2]: m[3] == 'true' for m in Line.finditer(open(path(game)).read())}[name]   # an unknown name stops the build
def allOn(game):
    text = open(path(game)).read(); open(path(game), 'w').write(Line.sub(r'\1true;', text)); return [m[2] for m in Line.finditer(text) if m[3] == 'false']
if __name__ == '__main__': print('on now: ' + (', '.join(allOn(sys.argv[1])) or 'nothing was off'))
