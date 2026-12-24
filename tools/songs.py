# The 12 themes of Assets/Music/tunes.txt as songs for the 4 voices of the CHGame (ArduwarsDX/Music.h). tools/dxcard.py puts them on the card.
# python3 tools/songs.py: builds them and runs the checks.
# Every note, drum hit, length and tempo is the one in tunes.txt. Added here: which instrument plays it, light kicks and hats around the drums, and voice 1:
# - themes with a tune: the chords, quiet. Where the tune rests or does not fit the chord: an echo of the tune.
# - match and battle themes (bass alone): no chords. The low tune again an octave up, soft, and its echo.
# Voices: 0 the tune, 1 chords and echo, 2 the bass, 3 the drums.
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tunes
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
Lengths = [1, 2, 3, 4, 6, 8, 12, 16]
Piece = 32
# the order in ArduwarsDX/instruments.h. The major chord stands right after each minor one
Off, Lead, Bass, BigKick, Snare, SoftLead, Echo, ShortChord, _, HeldChord, _, LightSnare, Hat, LowBass, Octave, OctaveEcho, SoftKick, SoftDrum, Heartbeat = range(19)
Chords = {"menu": "Dm C Dm A Bb F Dm A Dm C Bb A", "win": "D Bb/C D", "lose": "Dm/Am Bb/Am Dm",
  "scene1": "D C D C D A G C D C D Bb D A D A D C Bb A", "scene2": "Dm Bb Gm A Dm Bb Gm A Bb A A Dm",
  "scene3": "Dm Eb Dm C Bb A Dm Eb Dm Bb A Dm", "scene4": "Dm Bb C A Dm A Dm C Dm A Bb F Dm A F C Bb A Gm/A A"}
Root = {"C": 0, "D": 2, "Eb": 3, "F": 5, "G": 7, "A": 9, "Bb": 10}
SN, SD = 31, 30
def read(T, name, down, drums):   # (sixteenth, note, 0 a rest or a drum, length). The 200 empty bars after win and lose are left out
    out, at = [], 0
    for n in T[name]:
        p, l = n >> 3, Lengths[n & 7]
        if not n or (p == 0 and l == 16): break
        out.append((at, p if drums and p >= SD else p and 51 + p - down, l)); at += l
    return out, at
def song(T, name, tune, bass, tempo):
    ev = {}
    def put(x, v, snd, n=0):
        if x < end: ev.setdefault(x, {})[v] = (snd if n else 0, n)
    low, end = read(T, bass, 12, True); high = read(T, tune, 0, False)[0] if tune != "-" else []; alone = not high
    if high: assert end == sum(l for *_, l in high), name
    drum = [(x, n) for x, n, l in low if n in (SN, SD)]; halves = {x // 8 for x, _ in drum}; hits = {x for x, _ in drum}
    heart = name == "scene2"
    for x, n, l in low:   # the bass
        if n in (SN, SD): continue
        put(x, 2, LowBass if alone else Bass, n)
        if n and heart and l < 8: put(x, 3, Heartbeat, 57)              # the bass beats like a heart: a soft drum beats with it
        elif n and x % 8 == 0 and x // 8 in halves: put(x, 3, SoftKick if alone else BigKick, 60)   # a kick with the bass on beats 1 and 3
    for x, n in drum:
        roll = x - 1 in hits or x + 1 in hits
        if alone: put(x, 3, SoftDrum, 92)
        else: put(x, 3, LightSnare if roll and x % 4 else Snare, 100)
    if not alone and name not in ("lose", "scene2", "scene3"):   # light hats between, only in bars that have drums
        for x in range(2, end, 4):
            if x // 8 in halves and x not in hits and x - 1 not in hits: put(x, 3, Hat, 112)
    if alone:
        for x, n, l in low:   # half bars without a drum hold the tune
            if n and n not in (SN, SD) and x // 8 not in halves: put(x, 0, Octave, n + 12); put(x + 3, 1, OctaveEcho, n + 12)
        for h in halves:      # the drums are back: both stop
            if h - 1 not in halves: put(h * 8, 0, 0); put(h * 8 + 3, 1, 0)
        put(0, 1, 0)
        if 0 in halves: put(0, 0, 0)
    else:
        soft = lambda x: name in ("lose", "scene2") or (name == "scene4" and (x < 64 or x >= 288))
        for x, n, l in high: put(x, 0, SoftLead if soft(x) else Lead, n)
        chords = [c.split("/") for c in Chords[name].split()]; assert len(chords) == -(-end // 16), (name, end)
        held = name in ("lose", "scene2", "scene3"); before = None
        def tuneAt(x): return next(((n, l, a) for a, n, l in high if a <= x < a + l), (0, 0, 0))
        for x in range(0, end, 8) if held else range(2, end, 4):
            c = chords[x // 16]; c = c[x % 16 * len(c) // 16]; minor = c[-1] == "m"; r = Root[c.rstrip("m")]
            n, l, a = tuneAt(x); tones = [r, r + 4 - minor, r + 7]; long = soft(x) and not held
            if long and x % 8 != 2: continue
            rub = [m for m, k, b in map(tuneAt, range(x, min(x + (8 if held else 2), end))) if m and k >= 4 and any((m - t) % 12 in (1, 2, 10, 11) and (m - t) % 12 != 0 for t in tones) and all((m - t) % 12 for t in tones)]
            if rub or (not n and not held):   # an echo of the last tune note
                last = next(((m, b) for b, m, k in reversed(high) if m and b <= x - 2), None)
                if last: put(x, 1, Echo, last[0])
                continue
            put(x, 1, (HeldChord if held or long else ShortChord) + (not minor), 60 + (r + 2) % 12 - 2)
        put(0, 1, *ev.get(0, {}).get(1, (0, 0)))
    score, now = b"", 0
    for x in sorted(ev):
        if x > now: score += bytes([x - now - 1]); now = x
        for v, (snd, n) in sorted(ev[x].items()): score += bytes([128 | v << 5 | snd] + ([n] if snd else []))
    score += bytes([end - now - 1]); check(name, score, low, high, alone); once = name in ("win", "lose")
    return fill(name, score + (b"\x80\xA0\xC0" + b"\x7F" * 25 if once else b"")), int(tempo) * 5   # 200 bars of rest after the end tunes
def check(name, score, low, high, alone):
    got, i, x = {0: [], 1: [], 2: [], 3: []}, 0, 0
    while i < len(score):
        b = score[i]; i += 1
        if b < 128: x += b + 1; continue
        snd = b & 31; n = score[i] if snd else 0; i += snd > 0; got[b >> 5 & 3].append((x, snd, n))
    assert [(x, n) for x, _, n in got[2]] == [(x, n) for x, n, _ in low if n not in (SN, SD)], name + ": bass"
    if not alone: assert [(x, n) for x, _, n in got[0]] == [(x, n) for x, n, _ in high], name + ": tune"
    assert [x for x, s, _ in got[3] if s in (Snare, LightSnare, SoftDrum)] == [x for x, n, _ in low if n in (SN, SD)], name + ": drums"
    assert max(k & 31 for k in kinds(score)) < 19
def kinds(score):   # the bytes that start a note
    i = 0
    while i < len(score):
        if score[i] > 127: yield score[i]; i += score[i] & 31 > 0
        i += 1
def fill(name, score):   # up to whole pieces: a long wait in two parts lasts as long
    out, i = [], 0
    while i < len(score):
        n = 2 if score[i] > 127 and score[i] & 31 else 1
        out.append(score[i:i + n]); i += n
    more = -len(score) % Piece
    while more:
        k = max(range(len(out)), key=lambda k: out[k][0] if out[k][0] < 128 else -1); w = out[k][0]
        if not 0 < w < 128: sys.exit(f"{name}: no long wait left to fill the last piece")
        out[k:k + 1] = [bytes([w // 2]), bytes([w - w // 2 - 1])]; more -= 1
    return b"".join(out)
def build():   # [(name, score, tempo in quarter ms)], the scene theme of each mission (0: a match without one)
    src = open(ROOT + "/Assets/Music/tunes.txt").read()
    pitch, length = tunes.names(open(ROOT + "/ArduwarsFX/AWSounds.cpp").read())
    T = tunes.tunes(src, pitch, length); missions = tunes.themes(src, T)[1]
    out = [(t[0], *song(dict(T), *t)) for t in re.findall(r"^THEME\s+(\w+)\s+(\S+)\s+(\w+)\s+(\d+)", src, re.M)]
    assert all(len(s) % Piece == 0 and len(s) // Piece < 256 for _, s, _ in out)
    return out, missions
if __name__ == "__main__":
    for name, score, tempo in build()[0]: print(f"{name}: {len(score)} bytes, every note as in tunes.txt")
