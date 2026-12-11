// The two lower levels (D-99, D-100): Hell under the earth column and Deep Sea under the water
// column, the little devil the skeleton turns into at the bottom (John, 2026-12-04) and the sea god
// the merman turns into (John, 2026-12-06). Written
// in Node because this machine has no Python; it reads and writes PNGs with Node's own zlib and
// needs no packages. The colours are the mock's palette (pal.py) plus the few new ones below.
//
//   node depths.js      writes zone_hell_x1.png, zone_deep_sea_x1.png, char_hell_x1.png, char_deepsea_x1.png,
//                       puts the two tiles at the foot of both columns (x1 and x2), writes
//                       depths_check.png, and rebuilds zones-preview.html from preview_tpl.html.
'use strict';
const fs = require('fs'), zlib = require('zlib');

// ---------------------------------------------------------------- PNG, 8-bit RGB or RGBA
function crc32(buf) {
  let c, crc = 0xffffffff;
  for (let n = 0; n < buf.length; n++) {
    c = (crc ^ buf[n]) & 0xff;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    crc = (crc >>> 8) ^ c;
  }
  return (crc ^ 0xffffffff) >>> 0;
}
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
// An image is { w, h, a: Uint8Array of RGBA }.
function image(w, h) { return { w, h, a: new Uint8Array(w * h * 4) }; }
function encode(im) {
  const raw = Buffer.alloc((im.w * 4 + 1) * im.h);
  for (let y = 0; y < im.h; y++) {
    raw[y * (im.w * 4 + 1)] = 0;
    Buffer.from(im.a.buffer, y * im.w * 4, im.w * 4).copy(raw, y * (im.w * 4 + 1) + 1);
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(im.w, 0); ihdr.writeUInt32BE(im.h, 4); ihdr[8] = 8; ihdr[9] = 6;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr),
                        chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}
function decode(buf) {
  let p = 8, w = 0, h = 0, type = 0; const idat = [];
  while (p < buf.length) {
    const len = buf.readUInt32BE(p), t = buf.toString('ascii', p + 4, p + 8), d = buf.subarray(p + 8, p + 8 + len);
    if (t === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); type = d[9]; if (d[8] !== 8 || d[12]) throw new Error('8-bit, not interlaced only'); }
    if (t === 'IDAT') idat.push(d);
    p += 12 + len;
  }
  const bpp = type === 6 ? 4 : type === 2 ? 3 : 0; if (!bpp) throw new Error('RGB or RGBA only');
  const raw = zlib.inflateSync(Buffer.concat(idat)), stride = w * bpp, out = image(w, h);
  let prev = Buffer.alloc(stride);
  for (let y = 0; y < h; y++) {
    const f = raw[y * (stride + 1)], row = Buffer.from(raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1)));
    for (let i = 0; i < stride; i++) {
      const a = i >= bpp ? row[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
      let v = row[i];
      if (f === 1) v += a; else if (f === 2) v += b; else if (f === 3) v += (a + b) >> 1;
      else if (f === 4) { const pp = a + b - c, pa = Math.abs(pp - a), pb = Math.abs(pp - b), pc = Math.abs(pp - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
      row[i] = v & 255;
    }
    for (let x = 0; x < w; x++) for (let k = 0; k < 4; k++) out.a[(y * w + x) * 4 + k] = k < bpp ? row[x * bpp + k] : 255;
    prev = row;
  }
  return out;
}
const save = (name, im) => fs.writeFileSync(name, encode(im));
const load = (name) => decode(fs.readFileSync(name));
function scaled(im, s) {
  const o = image(im.w * s, im.h * s);
  for (let y = 0; y < o.h; y++) for (let x = 0; x < o.w; x++)
    for (let k = 0; k < 4; k++) o.a[(y * o.w + x) * 4 + k] = im.a[((y / s | 0) * im.w + (x / s | 0)) * 4 + k];
  return o;
}
function paste(dst, src, ox, oy) {
  for (let y = 0; y < src.h; y++) for (let x = 0; x < src.w; x++) {
    const X = ox + x, Y = oy + y, i = (y * src.w + x) * 4;
    if (X < 0 || Y < 0 || X >= dst.w || Y >= dst.h || src.a[i + 3] === 0) continue;
    for (let k = 0; k < 4; k++) dst.a[(Y * dst.w + X) * 4 + k] = src.a[i + k];
  }
}

// ---------------------------------------------------------------- the drawing kit, as in draw.py
const W = 160, H = 104;
const BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
function rng(seed) { let s = seed >>> 0; return () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296; }
function px(im, x, y, c) {
  x = Math.round(x); y = Math.round(y);
  if (!c || x < 0 || y < 0 || x >= im.w || y >= im.h) return;
  const i = (y * im.w + x) * 4; im.a[i] = c[0]; im.a[i + 1] = c[1]; im.a[i + 2] = c[2]; im.a[i + 3] = 255;
}
function band(im, y0, y1, c) { for (let y = Math.max(0, y0); y < Math.min(im.h, y1); y++) for (let x = 0; x < im.w; x++) px(im, x, y, c); }
function vgrad(im, stops, seam) {
  for (let i = 0; i < stops.length - 1; i++) {
    const [y0, c0] = stops[i], [y1, c1] = stops[i + 1];
    const s = seam || Math.min(14, Math.max(6, ((y1 - y0) / 3) | 0));
    band(im, y0, y1 - s, c0);
    for (let y = Math.max(0, y1 - s); y < Math.min(im.h, y1); y++) {
      const t = (y - (y1 - s)) / s;
      for (let x = 0; x < im.w; x++) px(im, x, y, BAYER[y % 4][x % 4] / 16 < t ? c1 : c0);
    }
  }
  const [yl, cl] = stops[stops.length - 1]; band(im, yl, im.h, cl);
}
function blob(im, cx, cy, r, c) {
  for (let y = Math.floor(cy - r); y <= cy + r; y++) for (let x = Math.floor(cx - r); x <= cx + r; x++)
    if ((x - cx) ** 2 + (y - cy) ** 2 <= r * r) px(im, x, y, c);
}
function speckle(im, y0, y1, pairs, r) {
  for (let y = y0; y < y1; y++) for (let x = 0; x < im.w; x++)
    for (const [c, p] of pairs) if (r() < p) { px(im, x, y, c); break; }
}

// ---------------------------------------------------------------- the palette
const P = {
  // from pal.py
  ug_soil3: [72, 48, 32], ug_dark: [40, 28, 20], ug_stone: [128, 128, 128], ug_stone2: [96, 96, 96],
  uw_deep: [20, 56, 112], uw_dark: [12, 32, 72], uw_bub: [200, 236, 252], uw_weed: [48, 144, 120],
  c_line: [24, 20, 28], fire_a: [255, 244, 190], fire_b: [255, 206, 96], fire_c: [248, 150, 64],
  // Hell: the rock goes from the deep rock's brown to a burnt red, over a lava lake.
  hl_rock: [56, 24, 20], hl_rock2: [84, 32, 24], hl_ash: [36, 16, 16], hl_glow: [148, 40, 24],
  hl_lava: [232, 96, 32], hl_lava2: [196, 56, 24], hl_hot: [255, 196, 88],
  // Deep Sea: the deep's blue down to near black, with a few cold lights.
  ds_dark: [8, 20, 48], ds_abyss: [6, 12, 30], ds_black: [4, 6, 16], ds_floor: [16, 22, 36],
  ds_floor2: [24, 32, 50], ds_cyan: [96, 240, 220], ds_cyan2: [40, 150, 150], ds_pink: [236, 120, 200],
  // the devil
  dv_red: [208, 56, 40], dv_red2: [148, 32, 32], dv_horn: [236, 224, 196], dv_eye: [255, 220, 80],
  dv_fang: [252, 252, 252], dv_hoof: [56, 24, 24],
  sg_green: [76, 150, 104], sg_green2: [40, 92, 70], sg_eye: [214, 255, 110], sg_wing: [104, 84, 140], sg_wing2: [64, 50, 96],
};

// ---------------------------------------------------------------- Hell
function hell() {
  const r = rng(41), im = image(W, H);
  // From the deep rock's colour at the top (it folds up into the tile above) to burnt red.
  vgrad(im, [[0, P.ug_dark], [26, P.hl_ash], [52, P.hl_rock], [78, P.hl_rock2]], 22);
  speckle(im, 0, 84, [[P.ug_soil3, 0.05], [P.hl_rock2, 0.05], [P.hl_ash, 0.05]], r);
  // Rocks, cooling to grey higher up.
  for (let i = 0; i < 20; i++) {
    const sx = (r() * W) | 0, sy = 4 + ((r() * 70) | 0), s = [3, 4, 5][(r() * 3) | 0];
    for (let y = sy; y < sy + s; y++) for (let x = sx; x < sx + s + 1; x++)
      px(im, x, y, sy < 30 ? (y === sy ? P.ug_stone2 : P.hl_ash) : (y === sy ? P.hl_rock2 : P.hl_rock));
  }
  // Cracks that glow, more of them the deeper it goes.
  for (let i = 0; i < 14; i++) {
    let x = (r() * W) | 0, y = 20 + ((r() * 60) | 0);
    const n = 6 + ((r() * 12) | 0), hot = y > 52;
    for (let k = 0; k < n; k++) {
      px(im, x, y, hot ? P.hl_lava2 : P.hl_glow);
      if (hot && k % 3 === 0) px(im, x, y, P.hl_lava);
      x += [-1, 0, 1][(r() * 3) | 0]; y += 1;
    }
  }
  // The lake: a dithered glow above it, a wavy hot edge, then lava.
  for (let y = 78; y < 86; y++) for (let x = 0; x < W; x++)
    if (BAYER[y % 4][x % 4] / 16 < (y - 78) / 10) px(im, x, y, P.hl_glow);
  for (let x = 0; x < W; x++) {
    const top = 86 + Math.round(1.5 * Math.sin(x / 7) + Math.sin(x / 3.1));
    for (let y = top; y < H; y++) {
      const deep = y - top;
      px(im, x, y, deep < 1 ? P.hl_hot : deep < 3 ? P.hl_lava : (BAYER[y % 4][x % 4] < 5 ? P.hl_lava : P.hl_lava2));
    }
  }
  // Pillars of rock standing in it, at the edges so the middle stays clear for the figure.
  for (const [cx, w, top] of [[12, 9, 58], [148, 10, 54], [36, 5, 72], [126, 6, 70]]) {
    for (let y = top; y < 92; y++) {
      const half = (w / 2 + (y - top) / 8) | 0;
      for (let x = cx - half; x <= cx + half; x++) px(im, x, y, x === cx + half ? P.hl_glow : (x - cx + y) % 5 ? P.hl_ash : P.hl_rock);
    }
  }
  return im;
}

// ---------------------------------------------------------------- Deep Sea
function deepSea() {
  const r = rng(43), im = image(W, H);
  // From the deep's colour at the top to near black: the light gives out.
  vgrad(im, [[0, P.ds_dark], [34, P.ds_abyss], [70, P.ds_black]], 26);
  // Marine snow, thinning out downward.
  for (let i = 0; i < 40; i++) {
    const x = (r() * W) | 0, y = (r() * 86) | 0;
    if (r() * 100 > y) px(im, x, y, r() < 0.3 ? P.uw_bub : P.ds_floor2);
  }
  // Cold lights: a few glowing specks, and two bell-shaped glows drifting off to the sides.
  for (let i = 0; i < 16; i++) {
    const x = (r() * W) | 0, y = 30 + ((r() * 56) | 0), c = r() < 0.75 ? P.ds_cyan : P.ds_pink;
    if (Math.abs(x - 80) < 16) continue;
    px(im, x, y, c);
    if (r() < 0.4) { px(im, x + 1, y, P.ds_cyan2); px(im, x, y + 1, P.ds_cyan2); }
  }
  // The two jellyfish that were painted here (28, 44 cyan and 134, 60 pink) now swim, drawn by the
  // plugin (D-154).
  // The floor: a trench edge either side, darker in the middle, the odd stalk.
  for (let x = 0; x < W; x++) {
    const d = Math.abs(x - 80) / 80, top = 90 + Math.round(10 * (1 - d * d) * 0.6) - Math.round(6 * d);
    for (let y = top; y < H; y++) px(im, x, y, y === top ? P.ds_floor2 : P.ds_floor);
  }
  for (const sx of [14, 30, 128, 146]) {
    let x = sx, y = 88 - Math.round(6 * Math.abs(sx - 80) / 80);
    for (let k = 0; k < 6 + ((r() * 8) | 0); k++) { px(im, x, y, P.uw_weed); y--; x += [-1, 0, 0, 1][(r() * 4) | 0]; }
  }
  return im;
}

// ---------------------------------------------------------------- the little devil, 20 x 29 like the skeleton
const DEVIL = [
  '....KK........KK....',
  '....KiK......KiK....',
  '....KiiKKKKKKiiK....',
  '....KZZZZZZZZZZK....',
  '....KZZZZZZZZZZK....',
  '....KZeKZZZZKeZK....',
  '....KZZZZZZZZZZK....',
  '....KZzKKKKKKzZK....',
  '.....KZZwZZwZZK.....',
  '......KZZZZZZK......',
  '.......KKKKKK.......',
  '....KKKZZZZKKK......',
  '...KZZZZZZZZZZK.....',
  '..KZZZZzZZzZZZZK....',
  '..KZZZZZZZZZZZZK....',
  '..KZKZZZZZZZZKZK....',
  '..KZKZZZZZZZZKZK....',
  '..KKKZZZZZZZZKKK....',
  '....KZZZZZZZZKKK....',
  '....KzzzzzzzzK.KZK..',
  '....KZZZZZZZZK..KZK.',
  '....KZZZKKZZZK..KZK.',
  '....KZZK..KZZK.KZK..',
  '....KZZK..KZZK.KzzK.',
  '....KZZK..KZZK..KK..',
  '....KZZK..KZZK......',
  '...KkkkK..KkkkK.....',
  '...KkkkK..KkkkK.....',
  '...KKKKK..KKKKK.....',
];
const DMAP = { K: P.c_line, Z: P.dv_red, z: P.dv_red2, i: P.dv_horn, e: P.dv_eye, w: P.dv_fang, k: P.dv_hoof };
// ---------------------------------------------------------------- the sea god, 28 x 31
// John, 2026-12-06: in the Deep Sea the merman becomes a tentacled sea god, as the skeleton becomes
// the devil in Hell. Our own sprite (approved by John 2026-12-06), a little bigger than the others
// so it looms. Drawn as left halves and mirrored.
const SEAGOD_HALF = [
  'K.............',
  'WK.........KKK',
  'WWK......KKGGG',
  'WwWK....KGGGgG',
  'WwwWK..KGGgGGG',
  'WwwWK..KGGGGGG',
  'WwwwWK.KGeeKGG',
  'WwwwWK.KGeeeGG',
  'WwwwwWKKgGGGGG',
  'WwwwwWKKGgGgGg',
  'WwwwwWK.KgKgKg',
  'WwwwwWKKGgKgKg',
  'WwWwwWKGGgGgGg',
  'W.WwWKGGGgGgGg',
  '..W.WKGGGGgGgG',
  '....KGKGGGgGgG',
  '....KGKGGgGGGG',
  '....KGKGGGGGGG',
  '....KGKGgGGGGG',
  '...KcKcKgGGGGG',
  '...K.K.KgGGGgG',
  '.......KgGGGgG',
  '.......KGgGGGG',
  '.......KKGGGGK',
  '.......KGGgGK.',
  '.......KGGgGK.',
  '.......KGGgGK.',
  '.......KgGGGK.',
  '........KGgGK.',
  '........KGgGK.',
  '........KGgGK.',
  '........KGgGK.',
  '.......KGGgGK.',
  '......KGGGGGK.',
  '......KKKKKKK.',
];
const SEAGOD = SEAGOD_HALF.map((h) => h + [...h].reverse().join(''));
// The wings' downstroke (John, 2026-12-11: they flap instead of the bob): the wing, its tip's
// outline included, drawn four rows lower and a pixel in, over nothing but empty pixels, so the arm
// and the body stay as they are.
function flapped(half) {
  const isWing = (r, c) => c <= 6 && ('Ww'.includes(half[r][c]) || (half[r][c] === 'K' && r < 3 && c === r));
  const out = half.map((row, r) => [...row].map((ch, c) => (isWing(r, c) ? '.' : ch)));
  for (let r = 0; r < half.length; r++)
    for (let c = 0; c <= 6; c++)
      if (isWing(r, c)) {
        const nr = r + 4, nc = c + 1;
        if (nr < out.length && out[nr][nc] === '.') out[nr][nc] = half[r][c];
      }
  return out.map((row) => row.join(''));
}
const SEAGOD_DOWN = flapped(SEAGOD_HALF).map((h) => h + [...h].reverse().join(''));
const GMAP = { K: P.c_line, G: P.sg_green, g: P.sg_green2, e: P.sg_eye, W: P.sg_wing, w: P.sg_wing2, c: P.dv_horn };

function sprite(rows, map) {
  rows.forEach((r, i) => { if (r.length !== rows[0].length) throw new Error('row ' + i + ' is ' + r.length + ' wide'); });
  const im = image(rows[0].length, rows.length);
  rows.forEach((r, y) => [...r].forEach((ch, x) => px(im, x, y, map[ch])));
  return im;
}

// ---------------------------------------------------------------- write it all
module.exports = { load, save, image, encode, decode, scaled, paste, hell, deepSea };
if (require.main === module) {
const tHell = hell(), tDeep = deepSea(), devil = sprite(DEVIL, DMAP), god = sprite(SEAGOD, GMAP);
save('zone_hell_x1.png', tHell);
save('zone_deep_sea_x1.png', tDeep);
save('char_hell_x1.png', devil);
save('char_deepsea_x1.png', god);
save('char_deepsea2_x1.png', sprite(SEAGOD_DOWN, GMAP));

// The bottom tile of each column (its sixth, 520 to 624) becomes the new level.
for (const [col, tile] of [['earth', tHell], ['water', tDeep]]) {
  const c = load(`column_${col}_x1.png`);
  if (c.w !== W || c.h !== H * 6) throw new Error(`column_${col}_x1.png is not 160 x 624`);
  paste(c, tile, 0, H * 5);
  // Under the water, Underwater's sand floor would cut straight onto the dark: it breaks open in
  // the middle instead, a shelf edge he sinks off, its sand ledges stepping down into the deep.
  if (col === 'water') {
    const sand = [176, 152, 104], sand2 = [120, 104, 76];
    for (let y = H * 5 - 14; y < H * 5 + 14; y++)
      for (let x = 0; x < W; x++) {
        const half = 26 + (y - (H * 5 - 14)) * 2.2 + 3 * Math.sin(x / 5);
        const d = Math.abs(x - 80);
        if (d < half) { if (y < H * 5) px(c, x, y, BAYER[y % 4][x % 4] < 10 ? P.ds_dark : P.uw_dark); }
        else if (d < half + 2) px(c, x, y, y < H * 5 ? sand2 : P.ds_floor2);
        else if (y >= H * 5) px(c, x, y, y < H * 5 + 4 ? sand2 : P.ds_floor);
      }
  }
  save(`column_${col}_x1.png`, c);
  save(`column_${col}_x2.png`, scaled(c, 2));
}

// A still to check without a browser: each new level with its figure, at 4x.
{
  const sheet = image(W * 2 + 4, H);
  paste(sheet, tHell, 0, 0); paste(sheet, devil, 70, 60);
  paste(sheet, tDeep, W + 4, 0);
  paste(sheet, god, W + 4 + 66, 58);
  for (let y = 0; y < H; y++) for (let x = W; x < W + 4; x++) px(sheet, x, y, [16, 14, 20]);
  save('depths_check.png', scaled(sheet, 4));
}

// The preview: the template with every picture embedded.
{
  const was = JSON.parse(fs.readFileSync('zones-preview.html', 'utf8').match(/const IMG = (\{[\s\S]*?\});/)[1]);
  const b64 = (f) => fs.readFileSync(f).toString('base64');
  const img = Object.assign({}, was, { col_earth: b64('column_earth_x1.png'), col_water: b64('column_water_x1.png'), hell: b64('char_hell_x1.png'), deepsea: b64('char_deepsea_x1.png') });
  const tpl = fs.readFileSync('preview_tpl.html', 'utf8');
  if (!tpl.includes('const IMG = IMAGES;')) throw new Error('template');
  fs.writeFileSync('zones-preview.html', tpl.replace('const IMG = IMAGES;', 'const IMG = ' + JSON.stringify(img) + ';'));
}
console.log('done');
}
