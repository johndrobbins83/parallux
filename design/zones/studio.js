// Land as a recording studio, and the figure rotting to bones on the way down (John, 2026-12-19).
// Writes column_studio_x1.png (the earth column with the studio in Land's place), char_rot1..4_x1.png,
// studio_check.png, and web-proto/studio.html from studio_tpl.html.   node studio.js
// It does not touch the art the plugin uses.
'use strict';
const fs = require('fs'), path = require('path');
process.chdir(__dirname);
const { load, save, image, scaled, paste } = require('./depths.js');

const W = 160, ROOF = 306, CEIL = 320, BACK = 373, GROUND = 382, EDGE = 399, SOIL = 408, CLEAN = 426;
const BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
function rng(seed) { let s = seed >>> 0; return () => (s = (Math.imul(s, 1664525) + 1013904223) >>> 0) / 4294967296; }
const C = {
  line: [24, 20, 28], wall: [186, 164, 140], wall2: [172, 148, 124], wallLit: [206, 186, 160], skirt: [108, 80, 60],
  foam: [84, 92, 116], foam2: [64, 70, 94], foam3: [108, 118, 144],
  roof: [120, 120, 128], roof2: [96, 96, 106], roofTop: [156, 156, 164], beam: [72, 72, 84], ceil: [222, 214, 200], ceil2: [188, 178, 164],
  wood: [168, 112, 68], wood2: [148, 94, 56], wood3: [124, 78, 46], rug: [148, 52, 56], rug2: [112, 36, 44], rug3: [216, 176, 104],
  slab: [132, 130, 134], slab2: [108, 106, 112],
  metal: [150, 152, 166], metal2: [98, 100, 116], black: [38, 36, 46], black2: [56, 54, 68], cone: [112, 110, 124],
  screen: [24, 44, 60], wave: [96, 232, 180], led: [104, 220, 96], amber: [248, 200, 88], red: [224, 60, 52], redDark: [108, 28, 32],
  gtr: [208, 96, 40], gtr2: [152, 60, 28], neck: [104, 68, 44], cream: [240, 228, 196], gold: [236, 196, 88], lamp: [255, 244, 190],
};

const col = load('column_earth_x1.png');
if (col.w !== W || col.h !== 624) throw new Error('column_earth_x1.png is not 160 x 624');
const px = (x, y, c) => { if (x < 0 || x >= W) return; const i = (y * W + x) * 4; col.a[i] = c[0]; col.a[i + 1] = c[1]; col.a[i + 2] = c[2]; col.a[i + 3] = 255; };
const rect = (x, y, w, h, c) => { for (let b = y; b < y + h; b++) for (let a = x; a < x + w; a++) px(a, b, c); };
const box = (x, y, w, h, c) => { rect(x, y, w, h, C.line); rect(x + 1, y + 1, w - 2, h - 2, c); };
const disc = (cx, cy, r, c) => { for (let y = -r; y <= r; y++) for (let x = -r; x <= r; x++) if (x * x + y * y <= r * r + r * 0.6) px(cx + x, cy + y, c); };
const r = rng(77);

// The soil under the slab: the underground's own rows from below the grass's last specks, turned over,
// so the join does not show.
for (let y = SOIL; y < CLEAN; y++) for (let x = 0; x < W; x++) { const i = ((CLEAN + (CLEAN - 1 - y)) * W + x) * 4; px(x, y, [col.a[i], col.a[i + 1], col.a[i + 2]]); }

// The roof from outside and above: gravel, an air conditioner, a vent and an aerial against the sky.
box(18, ROOF - 11, 24, 12, C.metal); for (let y = ROOF - 8; y < ROOF - 1; y += 2) rect(21, y, 10, 1, C.metal2); disc(36, ROOF - 5, 3, C.metal2); px(36, ROOF - 5, C.line);
box(118, ROOF - 7, 7, 8, C.metal2); box(116, ROOF - 9, 11, 3, C.metal);
rect(140, ROOF - 22, 1, 22, C.line); rect(135, ROOF - 20, 11, 1, C.line); rect(137, ROOF - 16, 7, 1, C.line); px(140, ROOF - 23, C.red);
rect(0, ROOF, W, 2, C.roofTop);
for (let y = ROOF + 2; y < CEIL - 3; y++) for (let x = 0; x < W; x++) { const v = r(); px(x, y, v < 0.1 ? C.beam : v < 0.35 ? C.roof2 : C.roof); }
rect(0, ROOF + 2, W, 1, C.roof2);
rect(0, CEIL - 4, W, 1, C.beam); rect(0, CEIL - 3, W, 2, C.ceil); rect(0, CEIL - 1, W, 1, C.ceil2);

// The back wall: warm boards, lit from three lamps, mid-toned so his black outline stands out.
for (let y = CEIL; y < BACK; y++) for (let x = 0; x < W; x++) {
  let lit = 0;
  for (const lx of [28, 80, 132]) { const d = Math.abs(x - lx) / (9 + (y - CEIL) * 0.55); lit = Math.max(lit, (1 - d) * (1.15 - (y - CEIL) / 60)); }
  px(x, y, lit > BAYER[y % 4][x % 4] / 16 + 0.05 ? C.wallLit : x % 10 === 0 ? C.wall2 : C.wall);
}
rect(0, BACK - 3, W, 3, C.skirt); rect(0, BACK - 3, W, 1, C.wood);
// Lamps.
for (const lx of [28, 80, 132]) { rect(lx - 4, CEIL, 9, 2, C.line); rect(lx - 3, CEIL + 1, 7, 2, C.lamp); }
// Acoustic foam, in wedges, either side.
for (const [x0, y0, n, m] of [[4, 327, 4, 2], [124, 327, 4, 2]]) {
  rect(x0 - 1, y0 - 1, n * 8 + 2, m * 8 + 2, C.line);
  for (let j = 0; j < m; j++) for (let i = 0; i < n; i++) for (let y = 0; y < 8; y++) for (let x = 0; x < 8; x++) {
    const k = (i + j) % 2 ? x : y; px(x0 + i * 8 + x, y0 + j * 8 + y, k % 4 === 0 ? C.foam3 : k % 4 === 3 ? C.foam2 : C.foam);
  }
}
// Two gold records, and the red light.
for (const x of [49, 111]) { box(x - 6, 328, 13, 13, C.cream); disc(x, 334, 4, C.gold); disc(x, 334, 1, C.red); }
box(72, 327, 17, 9, C.redDark);
['110.111.011', '101.100.100', '110.110.100', '101.100.100', '101.111.011'].forEach((s, y) => [...s].forEach((c, x) => { if (c === '1') px(75 + x, 329 + y, [255, 150, 130]); }));

// The floor: boards running away from us, a rug for him to stand on, and the slab's cut edge.
for (let y = BACK; y < EDGE; y++) for (let x = 0; x < W; x++) {
  const k = 0.75 + (y - BACK) / 50, u = Math.floor((x - 80) / (k * 11) + 100), joint = Math.abs(((x - 80) / (k * 11) + 100) - Math.round((x - 80) / (k * 11) + 100)) < 0.045;
  px(x, y, joint ? C.wood3 : (u * 7 + Math.floor((y + u * 5) / 9)) % 3 ? C.wood : C.wood2);
}
rect(0, BACK, W, 1, C.wood3);
for (let y = 378; y < 392; y++) { const half = 30 + Math.round((y - 378) * 0.8); for (let x = 80 - half; x <= 80 + half; x++) { const e = Math.min(y - 378, 391 - y, half - Math.abs(x - 80)); px(x, y, e < 1 ? C.rug2 : e === 2 ? C.rug3 : (x + y) % 8 === 0 && e > 3 ? C.rug2 : C.rug); } }
rect(0, EDGE, W, 1, C.wood3);
for (let y = EDGE + 1; y < SOIL; y++) for (let x = 0; x < W; x++) { const v = r(); px(x, y, v < 0.12 ? C.roof2 : v < 0.3 ? C.slab2 : C.slab); }
rect(0, SOIL - 1, W, 1, C.slab2);

// Left: the desk, a screen with a wave on it, a pair of monitors, the console.
box(5, 347, 10, 15, C.black); disc(10, 350, 1, C.cone); disc(9, 356, 2, C.cone); disc(10, 356, 2, C.cone); px(10, 356, C.black); px(9, 356, C.black);
box(43, 347, 10, 15, C.black); disc(48, 350, 1, C.cone); disc(47, 356, 2, C.cone); disc(48, 356, 2, C.cone); px(48, 356, C.black); px(47, 356, C.black);
box(17, 346, 24, 14, C.screen); rect(27, 360, 4, 2, C.line);
[1, 2, 1, 3, 4, 2, 1, 3, 5, 4, 2, 3, 1, 2, 4, 3, 1, 2, 1, 1].forEach((h, i) => rect(19 + i, 353 - (h >> 1), 1, h, C.wave));
rect(2, 362, 54, 1, C.line); rect(2, 363, 54, 3, C.black2); rect(2, 366, 54, 1, C.line);
for (let x = 4; x < 54; x += 3) { px(x, 364, x % 9 === 1 ? C.amber : C.metal); px(x, 365, C.metal2); }
for (const x of [4, 50]) { rect(x, 367, 4, 14, C.line); rect(x + 1, 367, 2, 13, C.wood3); }
rect(8, 368, 42, 9, C.wood3); rect(8, 368, 42, 1, C.line); rect(8, 376, 42, 1, C.line);
for (const x of [14, 28, 42]) { rect(x - 5, 370, 11, 5, C.black); for (let k = 0; k < 4; k++) px(x - 3 + k * 2, 372, k === 3 ? C.red : C.led); }

// Right: a microphone on its stand, an amplifier, a guitar.
rect(112, 352, 1, 28, C.line); rect(113, 352, 1, 28, C.metal2); rect(107, 380, 12, 1, C.line); rect(109, 379, 8, 1, C.metal2);
box(109, 341, 7, 11, C.metal); rect(110, 345, 5, 1, C.line); for (let y = 342; y < 345; y++) for (let x = 110; x < 115; x++) if ((x + y) % 2) px(x, y, C.metal2);
box(122, 357, 22, 23, C.black2); rect(124, 363, 18, 14, C.metal2); for (let y = 363; y < 377; y++) for (let x = 124; x < 142; x++) if ((x + y) % 2) px(x, y, C.black);
for (const x of [125, 128, 131, 134]) px(x, 360, C.cream); px(140, 360, C.red);
rect(151, 340, 3, 24, C.line); rect(152, 341, 1, 22, C.neck); box(150, 336, 5, 6, C.gtr2); px(149, 338, C.metal); px(155, 338, C.metal);
disc(152, 365, 5, C.line); disc(152, 374, 6, C.line); disc(152, 365, 4, C.gtr); disc(152, 374, 5, C.gtr); disc(152, 369, 3, C.gtr); rect(152, 360, 1, 12, C.neck); disc(152, 369, 1, C.line); rect(150, 375, 5, 1, C.cream);

save('column_studio_x1.png', col);

// ------------------------------------------------------------ rotting: four stages between him and the bones
const M = { K: C.line, H: [120, 72, 40], n: [214, 212, 160], z: [144, 180, 108], y: [96, 132, 80], G: [244, 226, 110], L: [240, 238, 220],
  T: [48, 128, 72], t: [32, 96, 56], P: [40, 56, 112], p: [30, 40, 80], B: [72, 48, 32],
  O: [204, 204, 190], o: [155, 155, 134] };
const ROT = [[        // 1: pale, sunken eyes, the first tears
  '......KKKKKKKK......', '.....KHHHHHHHHK.....', '....KHHHHHHHHHHK....', '....KHHHHHnHHHHK....', '....KHnnnnnnHnHK....', '....KHnnnnnnnnHK....',
  '....KnnKKnnKKnnK....', '....KnzzznnzzznK....', '....KnnnnnnnnnnK....', '.....KnnKKKKnnK.....', '......KnnnnnnK......', '.......KKKKKK.......',
  '....KKKTTTTKKK......', '...KTTTTTTTTTTK.....', '..KnTTTTTTTTTTnK....', '..KnTTnTTTTTTTnK....', '..KnTtTTTTnntTnK....', '..KKTTTTTTTnTTKK....',
  '...KTTTTTTTTTTK.....', '....KTTTTTTTTK......', '....KPPPPPPPPK......', '....KPPPPPPPPK......', '....KPPPKKPPPK......', '....KPnK..KPPK......',
  '....KPPK..KPPK......', '....KPPK..KPPK......', '...KBBBK..KBBBK.....', '...KBBBK..KBBBK.....', '...KKKKK..KKKKK.....'],
 [                    // 2: green, patchy, hair coming out, yellow eyes
  '......KKKKKKKK......', '.....KHHHzzHHHK.....', '....KHHzzzzHHHHK....', '....KHHzzyzzzHHK....', '....KHzzzzzzzzHK....', '....KzzyzzzzyzHK....',
  '....KzGKzzzKGzzK....', '....KzyyzzzyyzzK....', '....KzzzzzzyyzzK....', '.....KzKLKLKzzK.....', '......KzKKKzzK......', '.......KKKKKK.......',
  '....KKKTTzTKKK......', '...KTTTTTzzTTTK.....', '..KzTTTTTTTTTTzK....', '..KzTTyzTTTTtTzK....', '..KzTtzzTTyzzTyK....', '..KKTTTzTTzzTTKK....',
  '...KTTTTTTTzTTK.....', '....KTTKTTTTKK......', '....KPPPPPPPPK......', '....KPPpPPPPPK......', '....KPzPKKPPPK......', '....KzzK..KPPK......',
  '....KPzK..KPzK......', '....KPPK..KzyK......', '...KBBBK..KBzBK.....', '...KBBBK..KBBBK.....', '...KKKKK..KKKKK.....'],
 [                    // 3: half his face a skull, one arm bone, ribs through the shirt
  '......KKKKKKKK......', '.....KHzzzOOOOK.....', '....KHHzzyOOOOOK....', '....KHzzzzyOOOOK....', '....KzzzzyOOoOOK....', '....KzzyzzyOOOOK....',
  '....KzGKzyOKKKOK....', '....KzyyzyOKKKOK....', '....KzzzzyOOKOOK....', '.....KzKLKLKLOK.....', '......KzyKLKLK......', '.......KyzOOK.......',
  '....KKKTTzTKKK......', '...KOKTTTTzTTTK.....', '..KOKTTyzTTTTTzK....', '..KOKTTKOOOKTTzK....', '..KoKTtKKKKKTTyK....', '..KOKTTKOOOKTTKK....',
  '..KOKTTTKKKTTTK.....', '..KOKKTzTTTTKK......', '...KKPPPPPPPPK......', '....KPPpPPPzPK......', '....KPzPKKPPPK......', '....KzyK..KOOK......',
  '....KzzK..KooK......', '....KPzK..KOOK......', '...KBBBK..KBOBK.....', '...KBBBK..KBOBK.....', '...KKKKK..KKKKK.....'],
 [                    // 4: bones, with scraps of shirt, trousers and skin
  '.......KKKKKK.......', '......KzOOOOOK......', '.....KzzOOOOOOK.....', '.....KzyOOOOOOK.....', '.....KOKKOOKKOK.....', '.....KOKKOOKKOK.....',
  '.....KzyOOOOOOK.....', '.....KzOKooKOOK.....', '.....KOKOKOKOKOK....', '......KKOOOOKK......', '.......KoOOoK.......', '......KKTOOOKK......',
  '....KKTTTOOOOOKK....', '...KOOKTTTOOKKOOK...', '...KOK.KTTOOK.KzK...', '...KOK.KTooKK.KzK...', '...KoK.KTTOOK.KyK...', '...KOK.KKToKK.KOK...',
  '...KOK.KOOOOK.KOK...', '...KoK..KooK..KoK...', '...KOK.KPPPPK.KOK...', '...KOOKPPPPPPKOOK...', '....KKPPPKKPPPKK....', '......KPK..KOK......',
  '......KPK..KoK......', '......KOK..KOK......', '.....KBBBK.KOOOK....', '.....KBBBK.KoooK....', '.....KKKKK.KKKKK....']];
const rots = ROT.map((rows, n) => {
  if (rows.length !== 29) throw new Error(`stage ${n + 1} has ${rows.length} rows`);
  const im = image(20, 29);
  rows.forEach((s, y) => { if (s.length !== 20) throw new Error(`stage ${n + 1} row ${y} is ${s.length} wide`);
    [...s].forEach((ch, x) => { if (ch === '.') return; const c = M[ch]; if (!c) throw new Error('colour ' + ch); const i = (y * 20 + x) * 4; im.a.set([...c, 255], i); }); });
  save(`char_rot${n + 1}_x1.png`, im);
  return im;
});

// A still to check: the studio as Land shows it, and the six stages side by side.
{
  const sheet = image(W, 104 + 37);
  for (let y = 0; y < 104; y++) for (let x = 0; x < W; x++) for (let k = 0; k < 4; k++) sheet.a[(y * W + x) * 4 + k] = col.a[((y + 308) * W + x) * 4 + k];
  for (let i = 104 * W * 4; i < sheet.a.length; i += 4) sheet.a.set([72, 48, 32, 255], i);
  const kid = load('char_land_x1.png');
  paste(sheet, kid, 70, GROUND - 308 - 29);
  [kid, ...rots, load('char_underground_x1.png')].forEach((im, i) => paste(sheet, im, 8 + i * 25, 108));
  save('studio_check.png', scaled(sheet, 6));
}

// The page.
if (fs.existsSync('studio_tpl.html')) {
  const names = ['column_studio_x1', 'column_earth_x1', 'column_water_x1'];
  for (const c of ['land', 'sky', 'sky2', 'space', 'heaven', 'underground', 'underwater', 'hell', 'deepsea', 'deepsea2', 'rot1', 'rot2', 'rot3', 'rot4']) names.push(`char_${c}_x1`);
  for (const n of ['angel', 'bird', 'fish', 'sat', 'ufo']) for (const f of [0, 1]) names.push(`npc_${n}_${f}`);
  const img = {};
  for (const n of names) img[n.replace(/_x1$/, '')] = 'data:image/png;base64,' + fs.readFileSync(n + '.png').toString('base64');
  const out = fs.readFileSync('studio_tpl.html', 'utf8').replace('__IMAGES__', JSON.stringify(img));
  fs.writeFileSync(path.join('..', '..', 'web-proto', 'studio.html'), out);
  console.log('web-proto/studio.html', out.length, 'bytes');
}
