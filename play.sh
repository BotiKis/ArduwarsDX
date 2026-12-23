#!/bin/bash
# Play Arduwars DX in a window, in the CHGame simulator. Works from any folder.
# Arrows move, X (or B, Return) confirms, Z (or A, Backspace) goes back and pans fast while held.
# Needs the CHGame folder next to this one and SDL2 (brew install sdl2).
set -e
cd "$(dirname "$0")"
chgame="${CHGAME:-$PWD/../CHGame}"
command -v sdl2-config >/dev/null || { echo "SDL2 is missing: brew install sdl2"; exit 1; }
python3 tools/dxcard.py >/dev/null   # the SD card file
sim=$(cd "$chgame" && .venv/bin/chgame --sketch "$OLDPWD/ArduwarsDX" sim | tail -1)
[ -x "$sim" ] || { echo "The simulator did not build: $sim"; exit 1; }
mkdir -p build
c++ -O2 -std=c++17 tools/simwindow.cpp -o build/simwindow $(sdl2-config --cflags --libs)
CHSD_CARD="$PWD/ArduwarsDX/sdcard/AWDATA.BIN" exec build/simwindow "$sim" "$@"
