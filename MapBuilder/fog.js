// The Clouds: fog that hovers above everything on the map, units too. The game's card tool does the same (tools/mapfog.py): change both. Check: python3 tools/mapfog.py
const FOG_SHADES = [[255, 255, 255], [170, 204, 238], [136, 153, 170], [68, 102, 136]], FOG_LIGHTS = [.72, .42, .16];   // a cloud's colors on the map, each from this light on
let FOG_ORDER = [[0]];   // the order in which the pixels of 8 x 8 are covered
for (let i = 0; i < 3; i++) FOG_ORDER = [...FOG_ORDER.map(r => [...r.map(v => 4 * v), ...r.map(v => 4 * v + 2)]), ...FOG_ORDER.map(r => [...r.map(v => 4 * v + 3), ...r.map(v => 4 * v + 1)])];
// clouds: { data (ImageData: its gray is the light, its alpha the thickness), x, y }, back to front. step: where the game's clouds are on their way (0 to 7), none: in the middle. smooth: see-through without dots, for a view so small that the dots would turn into stripes.
// Every second cloud is in the even rows, the others in the odd ones, each covers a quarter of the pixels.
// -> the dots of the W x H map picture as RGBA, see-through where no cloud is
function fogDots(clouds, W, H, step = 3.5, smooth = false) {
  const n = W * H, thick = [0, 1].map(() => new Float64Array(n)), lit = [0, 1].map(() => new Float64Array(n)), seen = [0, 1].map(() => new Float64Array(n)), out = new Uint8ClampedArray(n * 4);
  clouds.forEach(({ data: { width, height, data }, x, y }, i) => {
    const k = i & 1;
    x += k ? 2 * step - 7 : 7 - 2 * step;   // neighbors drift against each other
    for (let v = Math.max(0, -y); v < Math.min(height, H - y); v++) for (let u = Math.max(0, -x); u < Math.min(width, W - x); u++) {
      const q = (v * width + u) * 4, at = (y + v) * W + x + u; if (!data[q + 3] || !smooth && (y + v ^ k) & 1) continue;
      const a = Math.floor((data[q + 3] + 8) / 17), p = .8 * a / 15;   // the light is mostly that of the cloud on top
      thick[k][at] += a / 15; lit[k][at] = lit[k][at] * (1 - p) + p * (Math.floor((data[q] + 8) / 17) * 17 - 100) / 135; seen[k][at] = seen[k][at] * (1 - p) + p;
    }
  });
  for (let at = 0; at < n; at++) {
    const x = at % W, y = (at - x) / W, k = y & 1;
    if (smooth) {
      const r = Math.min(thick[0][at], 1), s = Math.min(thick[1][at], 1); if (!r && !s) continue;
      const l = ((r && r * lit[0][at] / seen[0][at]) + (s && s * lit[1][at] / seen[1][at])) / (r + s);
      out.set([...FOG_SHADES[FOG_LIGHTS.filter(v => l < v).length], (r + s) / 4 * 255], at * 4); continue;
    }
    const r = thick[k][at], u = x - 2 * Math.round(k ? step : 7 - step);   // the order of the dots goes with the clouds
    if (!r || (x ^ y) & 1 || Math.min(r, 1) * 32 <= FOG_ORDER[y & 7][u & 7] + .5) continue;
    const l = lit[k][at] / seen[k][at] + (FOG_ORDER[(y >> 1) + 3 & 7][(u >> 1) + 5 & 7] / 64 - .5) * .16;   // a little rough between two shades
    out.set([...FOG_SHADES[FOG_LIGHTS.filter(v => l < v).length], 255], at * 4);
  }
  return out;
}
