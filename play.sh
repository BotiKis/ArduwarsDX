#!/bin/bash
# Play Arduwars DX in a window, in the CHGame simulator. Works from any folder.
# Arrows move, X (or B, Return) confirms, Z (or A, Backspace) goes back and pans fast while held.
# ./play.sh all   the same with every unfinished feature switched on (ArduwarsDX/Features.h). It has its own saves.
# Needs the CHGame folder next to this one and SDL2 (brew install sdl2).
set -e
cd "$(dirname "$0")"
chgame=$(cd "${CHGAME:-$PWD/../CHGame}" >/dev/null && pwd)
if [ "$1" = all ]; then   # a copy in build/all with all switches on. Only what changed is copied, so the card file is made again only after a change
  shift
  mkdir -p build/all
  rsync -a --delete --exclude /build --exclude .git --exclude /spikes --exclude sdcard --exclude ArduwarsDX/build --exclude Features.h ./ build/all/
  cp ArduwarsDX/Features.h build/all/ArduwarsDX/Features.new
  mv build/all/ArduwarsDX/Features.new build/all/ArduwarsDX/Features.h
  python3 tools/features.py build/all
  CHGAME="$chgame" exec build/all/play.sh "$@"
fi
command -v sdl2-config >/dev/null || { echo "SDL2 is missing: brew install sdl2"; exit 1; }
card=ArduwarsDX/sdcard/AWDATA.BIN   # the SD card file, made again (about 20 s) only after a change
if [ ! -f "$card" ] || [ -n "$(find Assets tools ArduwarsFX/fxdata/loca.txt -newer "$card" ! -name '*.pyc' -type f | head -1)" ]; then
  python3 tools/dxcard.py >/dev/null
fi
sim=$(cd "$chgame" && .venv/bin/chgame --sketch "$OLDPWD/ArduwarsDX" sim | tail -1)
[ -x "$sim" ] || { echo "The simulator did not build: $sim"; exit 1; }
mkdir -p build
c++ -O2 -std=c++17 tools/simwindow.cpp -o build/simwindow $(sdl2-config --cflags --libs)
CHSD_CARD="$PWD/$card" exec build/simwindow "$sim" "$@"
