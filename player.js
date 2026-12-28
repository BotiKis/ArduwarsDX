// Runs the game in the CHGame player and keeps its save. The look is in index.html, which fills Game before this file.
// Game (numbers from build.py): size: bytes of the card, raw: of the card as pack.c leaves it. The download: load bytes in files of piece bytes,
// first the packed player and program (first bytes, unpacked the three of code), then the packed card. mark: of this download.
// button(percent, text, again) while it loads, wrong(text), shown(), note(text).
'use strict';
const SaveBytes = 1024, SaveKey = 'arduwars-dx-save';
let card, started = false;   // card: the number of each block (4 bytes), then the different blocks. The save's two come first
const Blocks = Game.size / 512 * 4;

// ---- the save: 1 KB on the card. The browser keeps a copy, the rest of the card never changes
const store = {
  get() { try { return localStorage.getItem(SaveKey); } catch (e) { return null; } },
  set(t) { try { localStorage.setItem(SaveKey, t); return true; } catch (e) { return false; } },
};
const saveText = () => btoa(String.fromCharCode(...card.subarray(Blocks, Blocks + SaveBytes)));
function restore() {
  const t = store.get();
  if (!t) return;
  try {
    const b = Uint8Array.from(atob(t), c => c.charCodeAt(0));
    if (b.length === SaveBytes) card.set(b, Blocks);
  } catch (e) {}   // damaged: start without it
}
function keepSaving() {
  let kept = saveText(), last = kept;
  if (!store.set(kept)) Game.note('This browser does not keep your save. Your match is gone when you close the page.');
  const saving = setInterval(() => {   // kept when it stands still for one step: never half of a write
    const t = saveText();
    if (t === last && t !== kept && store.set(t)) kept = t;
    last = t;
  }, 200);
  window.addEventListener('pagehide', e => {   // give the card's memory back at once: after a few reloads Safari held 1.4 GB, now 0.6
    if (e.persisted || !card.buffer.transfer) return;
    clearInterval(saving);   // first: an empty card must not become the save
    card.buffer.transfer(0);
  });
}

// ---- the download: starts with the page. A piece that stands still is asked for again, for as long as the page is open. What has arrived stays in the browser
const db = new Promise(r => {
  setTimeout(r, 2000);   // without it the pieces are only not kept
  try { const q = indexedDB.open('arduwars-dx', 1); q.onupgradeneeded = () => q.result.createObjectStore('pieces'); q.onsuccess = () => r(q.result); q.onerror = () => r(); } catch (e) { r(); }
});
const kept = async (what, ...a) => { const d = await db; return d && new Promise(r => { try { const q = d.transaction('pieces', 'readwrite').objectStore('pieces')[what](...a); q.onsuccess = () => r(q.result); q.onerror = () => r(); } catch (e) { r(); } }); };
let loaded = 0;
const wait = ms => new Promise(r => setTimeout(r, ms)), asleep = new Set(), megabytes = n => (n / 1e6).toFixed(1);
const goOn = () => { for (const f of [...asleep]) f(); };   // ask again now
class Wrong extends Error {}   // its text is for the player
async function get(i) {
  const key = Game.mark + '/' + i, size = Math.min(Game.piece, Game.load - i * Game.piece), old = await kept('get', key);
  if (old && old.byteLength === size) { loaded += size; return old; }
  for (let tries = 1; ; tries++) {
    const stop = new AbortController(), data = new Uint8Array(size), end = () => stop.abort();
    let n = 0, timer;
    const alive = () => { clearTimeout(timer); timer = setTimeout(end, 8000); };
    asleep.add(end); alive();
    try {
      const r = await fetch(`load${i}.dat?${Game.mark}`, { signal: stop.signal });
      if (!r.ok) throw new Error(r.status);
      const from = r.body.getReader();
      for (let p; !(p = await from.read()).done;) { data.set(p.value, n); n += p.value.length; loaded += p.value.length; alive(); }
      if (n !== size) throw new Error('only ' + n);
      kept('put', data.buffer, key);
      return data.buffer;
    } catch (e) { loaded -= n; console.warn('download', i, 'try', tries, e); } finally { clearTimeout(timer); asleep.delete(end); }
    await new Promise(r => { const f = () => { asleep.delete(f); r(); }; asleep.add(f); setTimeout(f, Math.min(tries, 8) * 500); });
  }
}
const files = (async () => {
  kept('delete', IDBKeyRange.upperBound(Game.mark + '/', true)); kept('delete', IDBKeyRange.lowerBound(Game.mark + '0'));   // of another version
  const got = Array(Math.ceil(Game.load / Game.piece));
  let next = 0;
  const line = async () => { while (next < got.length) { const i = next++; got[i] = await get(i); } };
  await Promise.all([line(), line(), line()]);
  return new Blob(got);
})();
files.catch(() => {});   // told to the player after the click

// ---- the card
async function unzip(blob, size) {
  const raw = new Uint8Array(size), from = blob.stream().pipeThrough(new DecompressionStream('deflate')).getReader();
  let n = 0;
  for (let p; !(p = await from.read()).done; n += p.value.length) raw.set(p.value, n);
  if (n !== size) throw new Error('unpacked: ' + n);
  return raw;
}
async function unpack(raw, percent) {   // see pack.c
  const [size, ...kinds] = new Uint32Array(raw.buffer, 0, 4), at = [16, 16 + kinds[0], 16 + kinds[0] + kinds[1]], out = new Uint8Array(size);
  let from = at[2] + kinds[2], n = 0, rest = performance.now();
  const number = k => { let v = 0, s = 0, b; do { b = raw[at[k]++]; v |= (b & 127) << s; s += 7; } while (b > 127); return v; };
  while (n < size) {
    for (let i = 0; i < 4096 && n < size; i++) {
      const fresh = number(0); let copy = number(1); const start = n + fresh - number(2);
      out.set(raw.subarray(from, from += fresh), n); n += fresh;
      while (copy > 0) { const c = Math.min(copy, n - start); out.copyWithin(n, start, start + c); n += c; copy -= c; }   // may read what it has just written
    }
    if (performance.now() - rest > 50) { percent(n / size); await wait(0); rest = performance.now(); }
  }
  const numbers = new Int32Array(out.buffer, 0, Game.size / 512);
  for (let i = 1; i < numbers.length; i++) numbers[i] += numbers[i - 1];
  return out;
}
// The player reads the card as one file of Game.size bytes. Only the save is written, what else is written stays out: a block may stand in many places.
function cardFile(FS) {
  const numbers = new Int32Array(card.buffer, 0, Game.size / 512), each = (at, end, step) => {
    while (at < end) { const block = numbers[at >>> 9], n = Math.min(512 - (at & 511), end - at); step(Blocks + block * 512 + (at & 511), n, block); at += n; }
  };
  FS.writeFile('/card.img', new Uint8Array(0));
  const node = FS.lookupPath('/card.img').node;
  node.usedBytes = Game.size;
  node.stream_ops = { ...node.stream_ops,
    read(stream, to, offset, length, at) {
      const end = Math.min(Game.size, at + length), all = Math.max(0, end - at);
      each(at, end, (from, n) => { to.set(card.subarray(from, from + n), offset); offset += n; });
      return all;
    },
    write(stream, from, offset, length, at) {
      each(at, Math.min(Game.size, at + length), (to, n, block) => { if (block < 2) card.set(from.subarray(offset, offset + n), to); offset += n; });
      return length;
    },
  };
}

// A phone that runs out of memory loads the page anew without a word. The mark from before tells it.
const starting = { is: () => { try { return sessionStorage.getItem('starting'); } catch (e) { return null; } }, set: on => { try { on ? sessionStorage.setItem('starting', 1) : sessionStorage.removeItem('starting'); } catch (e) {} } };
if (starting.is()) Game.note('The browser stopped the page while the game was starting. Most likely the memory was full. Close other tabs and apps, then press Play again.');
starting.set(false);
window.addEventListener('pagehide', () => starting.set(false));

const wrong = e => { console.error(e); starting.set(false); Game.wrong(e instanceof Wrong ? e.message : e instanceof RangeError ? 'There is not enough memory for the game. Close other tabs and apps, then try again.' : 'The game did not start. Update your browser or try another one.'); };
async function play() {
  if (started) return;
  started = true;
  try {
    if (!window.DecompressionStream || !window.WebAssembly) throw new Wrong('This browser is too old for the game. Update it or try another one.');
    const t = performance.now();
    let was = 0, moved = t;
    const look = setInterval(() => {
      const now = performance.now(), sum = `${megabytes(loaded)} of ${megabytes(Game.load)} MB`;
      if (loaded !== was) { was = loaded; moved = now; }
      const still = now - moved > 25000;
      Game.button(loaded / Game.load * 80, still ? `The connection stands still at ${sum}. What has arrived is kept, and the page goes on by itself when the line is back.`
        : now - moved > 5000 ? `Nothing comes in. Trying again, ${sum} so far.` : now - t > 3000 ? sum : '', still && (() => { moved = performance.now(); goOn(); }));
    }, 100);
    const got = await files.finally(() => clearInterval(look));
    starting.set(true);
    Game.button(80, '');
    const [script, wasm, bin] = await unzip(got.slice(0, Game.first), Game.code.reduce((a, b) => a + b)).then(d => { let n = 0; return Game.code.map(l => d.slice(n, n += l)); });
    let raw = await unzip(got.slice(Game.first), Game.raw);
    card = await unpack(raw, p => Game.button(80 + p * 15, ''));
    raw = null;
    restore();
    run(bin, script, wasm);
  } catch (e) { if (!(e instanceof Wrong) && !(e instanceof RangeError)) kept('clear'); wrong(e); }   // a damaged piece must not come back
}

function run(bin, script, wasm) {
  const broken = e => { running(); wrong(e && (e.error || e.reason) || e); };
  const late = setTimeout(broken, 60000, new Error('no start after a minute'));
  const running = () => { clearTimeout(late); window.removeEventListener('error', broken); window.removeEventListener('unhandledrejection', broken); };
  window.addEventListener('error', broken); window.addEventListener('unhandledrejection', broken);
  const canvas = document.getElementById('canvas');
  canvas.addEventListener('webglcontextlost', () => Game.lost());   // after a restart of the graphics card the player can not draw again
  window.Module = {
    canvas,
    arguments: ['/ArduwarsDX.bin', '--board', 'rev1', '--sd', '/card.img'],
    preRun: [() => {
      try { localStorage.removeItem('chgame_rotation:ArduwarsDX.bin'); } catch (e) {}   // never start sideways
      const FS = Module.FS;
      FS.writeFile('/ArduwarsDX.bin', bin);
      cardFile(FS);
      FS.syncfs = (load, done) => (done || load)(null);   // the player would try to keep the whole card in the browser
    }],
    postRun: [() => { running(); keepSaving(); evenTime(); firstPicture(canvas); }],
    onAbort: broken,
    instantiateWasm(imports, then) {
      // The player asks how pictures are timed before its main loop exists, hears "not with the screen", and then waits for each picture in a loop that blocks the
      // page: always 100% busy, and on a phone too little is left for the sound, which is the game's clock. So: with every picture of the screen (1), each one (1).
      hook(imports, '_emscripten_get_main_loop_timing', (mode, value) => { if (mode) HEAP32[mode >> 2] = 1; if (value) HEAP32[value >> 2] = 1; });
      soundBits(imports);
      WebAssembly.instantiate(wasm, imports).then(r => then(r.instance)).catch(broken);
      return {};
    },
  };
  const s = document.createElement('script');
  s.src = URL.createObjectURL(new Blob([script], { type: 'text/javascript' })); s.onerror = broken;
  document.body.append(s);
}

// The start card stays until the game draws: before that the screen is black for a moment.
function firstPicture(canvas) {
  const c = document.createElement('canvas'), x = c.getContext('2d', { willReadFrequently: true }), t0 = performance.now();
  c.width = c.height = 16;
  const look = () => {
    x.drawImage(canvas, canvas.width * .2, canvas.height * .2, canvas.width * .6, canvas.height * .6, 0, 0, 16, 16);
    const seen = x.getImageData(0, 0, 16, 16).data.filter((v, i) => i % 4 < 3 && v > 60).length > 40, dt = performance.now() - t0;
    if ((seen && dt > 2600) || dt > 20000) { starting.set(false); Game.shown(); } else requestAnimationFrame(look);   // 2.6 s: until then the player shows its own message
  };
  requestAnimationFrame(look);
}

// The game's clock is the sound: the player computes as much as the sound takes. By itself that is 43 ms at once, so the game moved in 24 jumps a second, and it
// stood still when the sound did (still blocked, a phone call, headphones pulled out). So the page takes the sound in the sound device's place, in bits of 5 ms
// (soundBits), evenly with each picture of the screen, and hands it to the device from a store of its own.
const Bit = 128, Out = 1024, Store = 8192, Lead = Out + 1536;   // samples. Lead: what the store should hold when the device takes its next Out
const heard = { level: 0, empty: 0 };
function evenTime() {
  const s = window.Module.SDL3, node = s && s.audio_playback && s.audio_playback.scriptProcessorNode;
  if (!node) return;   // no sound at all: the player runs by the clock
  const context = s.audioContext, rate = context.sampleRate, take = node.onaudioprocess, size = node.bufferSize;
  const bit = context.createBuffer(2, size, rate), store = new Float32Array(Store), out = context.createScriptProcessor(Out, 0, 1);
  let put = 0, got = 0, due = 0, trim = 0, last = performance.now(), alive = last;
  node.onaudioprocess = null; node.disconnect();   // SDL makes two channels, both the same: the game has one
  out.onaudioprocess = e => {
    const to = e.outputBuffer.getChannelData(0), level = put - got;
    alive = performance.now(); heard.level = level;
    if (level > Store / 2) got = put - Lead;   // it did not play for a while: go on with what is new
    else trim = Math.max(-.01, Math.min(.01, trim * .9 + (Lead - level) / rate * .1));   // the two clocks are never quite the same
    if (level < Out) heard.empty++;
    for (let i = 0; i < Out; i++) to[i] = got < put ? store[got++ % Store] : 0;
  };
  out.connect(context.destination);
  const picture = () => {
    const now = performance.now();
    due += Math.min(now - last, 100) / 1000 * rate * (1 + trim); last = now;   // the page was asleep: nothing to catch up
    for (; due >= size; due -= size) {
      take({ outputBuffer: bit });
      const from = bit.getChannelData(0);
      for (let i = 0; i < size; i++) store[put++ % Store] = from[i];
      if (put - got > Store) got = put - Store;
    }
    if (now - alive > 250 && navigator.userActivation && navigator.userActivation.hasBeenActive) sound();
    requestAnimationFrame(picture);
  };
  picture();
}
// SDL, the player's sound library, takes this setting from the environment, which a page can only add to on the way.
function soundBits(imports) {
  const text = `SDL_AUDIO_DEVICE_SAMPLE_FRAMES=${Bit}\0`; let count, size;
  const { _environ_sizes_get: sizes, _environ_get: get } = Object.fromEntries(Object.values(imports).flatMap(Object.values).map(f => [f.name, f]));
  hook(imports, '_environ_sizes_get', (n, s) => { sizes(n, s); count = HEAPU32[n >> 2]++; size = HEAPU32[s >> 2]; HEAPU32[s >> 2] += text.length; return 0; });
  hook(imports, '_environ_get', (list, at) => { get(list, at); HEAPU32[(list >> 2) + count] = at + size; for (let i = 0; i < text.length; i++) HEAPU8[at + size + i] = text.charCodeAt(i); return 0; });
}
const hook = (imports, name, f) => { for (const g of Object.values(imports)) for (const k in g) if (g[k].name === name) g[k] = f; };

// ---- the buttons: keys, touch and mouse end up here. The player sees only these six keys, none of its own (reset, pause, turn the screen)
const Codes = { up: ['ArrowUp', 38], down: ['ArrowDown', 40], left: ['ArrowLeft', 37], right: ['ArrowRight', 39], a: ['KeyX', 88], b: ['KeyZ', 90] };
const Keys = { arrowup: 'up', arrowdown: 'down', arrowleft: 'left', arrowright: 'right', x: 'b', s: 'b', b: 'b', enter: 'b', ' ': 'b', z: 'a', y: 'a', a: 'a', backspace: 'a' };   // y: z on German keyboards
const held = {}, queue = {}, busy = {};
for (const b in Codes) { held[b] = new Set(); queue[b] = []; }
function send(b, down) {
  const [code, n] = Codes[b], e = new KeyboardEvent(down ? 'keydown' : 'keyup', { code, key: code.replace('Key', '').replace(/^.$/, c => c.toLowerCase()), keyCode: n, which: n, bubbles: true, cancelable: true });
  e.ours = true; window.dispatchEvent(e);
}
function next(b) {   // each press and each pause lasts 100 ms or longer: the game looks at its buttons once a picture and would miss a quick tap
  busy[b] = queue[b].length > 0;
  if (busy[b]) { send(b, queue[b].shift()); setTimeout(next, 100, b); }
}
function hold(b, who, down) {
  const was = held[b].size > 0;
  if (down) held[b].add(who); else held[b].delete(who);
  if (was !== held[b].size > 0) { queue[b].push(!was); if (!busy[b]) next(b); }
}
function letGo() { for (const b in held) for (const who of [...held[b]]) hold(b, who, false); }
const sound = () => { const c = window.Module && Module.SDL3 && Module.SDL3.audioContext; if (c && c.state !== 'running') c.resume().catch(() => {}); };

for (const kind of ['keydown', 'keyup', 'keypress']) window.addEventListener(kind, e => {
  if (e.ours) return;
  if (Game.open()) return e.stopImmediatePropagation();   // the start card has the keys: Enter and Tab still work there, the player gets none
  if (e.ctrlKey || e.metaKey || e.altKey) return e.stopImmediatePropagation();
  const b = Keys[e.key.toLowerCase()];
  e.stopImmediatePropagation();
  if (!b) return;
  e.preventDefault(); sound();
  if (!e.repeat && kind !== 'keypress') hold(b, e.code || e.key, kind === 'keydown');
}, true);
window.addEventListener('blur', letGo);
document.addEventListener('visibilitychange', () => { if (document.hidden) letGo(); });
window.addEventListener('pointerdown', sound, true); window.addEventListener('pointerup', sound, true);

// A gamepad goes to the player directly. Its buttons to turn the screen (3), SELECT (8) and START (9, held: restart) stay out, as on the keyboard.
if (navigator.getGamepads) {
  const pads = navigator.getGamepads.bind(navigator), off = { pressed: false, touched: false, value: 0 };
  navigator.getGamepads = () => [...pads()].map(p => p && { id: p.id, index: p.index, connected: p.connected, mapping: p.mapping, timestamp: p.timestamp, axes: p.axes, buttons: p.buttons.map((b, i) => [3, 8, 9].includes(i) ? off : b) });
}

// Touch buttons: every element with data-b, "up" or "a". The D-pad is one element with data-b="pad", the finger may slide on it.
function touch(el) {
  const now = new Map();
  const at = e => {
    if (el.dataset.b !== 'pad') return [el.dataset.b];
    const r = el.getBoundingClientRect(), x = (e.clientX - r.left) / r.width - .5, y = (e.clientY - r.top) / r.height - .5;
    if (Math.hypot(x, y) < .1) return [];
    const w = Math.abs(x), h = Math.abs(y), bs = [];   // between two arms both count. Straight ahead has twice the room of a diagonal: menus want one
    if (w > h * .577) bs.push(x < 0 ? 'left' : 'right');
    if (h > w * .577) bs.push(y < 0 ? 'up' : 'down');
    return bs;
  };
  const set = (e, bs) => {
    const old = now.get(e.pointerId) || [], who = 'touch' + e.pointerId;
    for (const b of old) if (!bs.includes(b)) hold(b, who, false);
    for (const b of bs) if (!old.includes(b)) hold(b, who, true);
    bs.length ? now.set(e.pointerId, bs) : now.delete(e.pointerId);
    el.dataset.on = [...new Set([...now.values()].flat())].join(' ');
  };
  el.addEventListener('pointerdown', e => { e.preventDefault(); el.setPointerCapture(e.pointerId); set(e, at(e)); });
  el.addEventListener('pointermove', e => { if (el.hasPointerCapture(e.pointerId)) set(e, at(e)); });
  for (const k of ['pointerup', 'pointercancel', 'lostpointercapture']) el.addEventListener(k, e => set(e, []));
  el.addEventListener('contextmenu', e => e.preventDefault());
  el.addEventListener('touchstart', e => e.preventDefault(), { passive: false });   // no click of the browser after a quick tap: it made the game miss the press
}
document.querySelectorAll('[data-b]').forEach(touch);
