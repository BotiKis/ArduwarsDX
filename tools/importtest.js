// The check of the Map Builder's picture import: node tools/importtest.js
const fs = require('fs'), path = require('path'), assert = require('assert'), dir = path.join(__dirname, '../MapBuilder/');
const m = { exports: {} }; new Function('module', fs.readFileSync(dir + 'art.js', 'utf8') + fs.readFileSync(dir + 'import.js', 'utf8') + ';module.exports.PALETTE = PALETTE;')(m);
const { matcher, colorize, cellColors, adjust, PALETTE } = m.exports, none = new Set(), known = new Set(PALETTE.map(String));
for (const how of ['near', 'light', 'hue']) PALETTE.forEach(c => assert.deepEqual(PALETTE[matcher(how, none)(...c)], c));   // a map color stays (number 2 repeats 3)
assert([0, 1, 8, 9].includes(matcher('near', none)(120, 120, 120)));                     // gray stays gray
assert.notEqual(matcher('near', new Set([10]))(...PALETTE[10]), 10);                       // a color left out is not used
// a picture of 8x6 pixels, 4x4 samples each: a slope of colors, the left column empty
const ow = 8, oh = 6, S = 4, Wc = ow * S, d = new Uint8ClampedArray(Wc * oh * S * 4), mask = new Uint8Array(Wc * oh * S);
for (let p = 0; p < mask.length; p++) { const x = p % Wc, y = (p - x) / Wc; d.set([x * 7, y * 9, 200 - x * 3, 255], p * 4); mask[p] = x >= S ? 1 : 0; }
const seen = new Set();
for (const how of ['sharp', 'soft', 'ssim', 'dpid', 'kcent', 'slic', 'edge']) for (const dither of ['', 'smooth', 'light', 'pattern', 'checker']) {
  const cells = cellColors({ ow, oh, S, Wc, d, m: mask }, how, matcher('near', new Set([5]))), out = colorize(cells, matcher('near', new Set([5])), dither, .5);
  for (let c = 0; c < ow * oh; c++) { const px = String([...out.slice(c * 4, c * 4 + 3)]); assert.equal(out[c * 4 + 3], c % ow ? 255 : 0, how); if (c % ow) assert(known.has(px) && px !== String(PALETTE[5]), how + dither); }
  seen.add(how + dither + out.join());
}
assert.equal(seen.size, 35);
const flat = { w: 4, h: 4, has: new Uint8Array(16).fill(1), col: new Float32Array(48).map((_, i) => PALETTE[14][i % 3]), pick: null };   // one map color, spread errors: nothing to spread
assert(colorize(flat, matcher('near', none), 'smooth', 1).every((v, i) => v === [...PALETTE[14], 255][i % 4]));
const px = new Uint8ClampedArray([10, 200, 30, 255]); adjust(px, 0, 0, 0); assert.deepEqual([...px], [10, 200, 30, 255]); adjust(px, 0, 0, -100); assert(px[0] === px[1] && px[1] === px[2]);
console.log('import: test ok');
