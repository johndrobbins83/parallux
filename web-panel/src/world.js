// The world on Parallux's screen, for the Axis panel: the studio, the places above and below it, and the traveller. It is
// web-proto/studio.html's own drawing (D-178), which plugin/World.cpp was built from (D-179), with the page around it taken
// off. Change the world there and in World.cpp first, then here.
//   const world = makeWorld(canvas, pics, { still });   pics: the art by name, as images
//   world.to(axis, water); world.step();                axis -100 to 100; step 60 times a second
export function makeWorld(canvas, pics, { still = false } = {}) {
  canvas.width = 160; canvas.height = 104;
  const TW = 160, TH = 104, COLH = TH * 6, FIG = 29;
  const VIEW = 104;
  const GROUND = TH * 3 + 70, SCROLL0 = GROUND - 74, DEEP = -70, CRUST = TH * 5;
  // The studio: its roof, the ceiling's underside, and where the Axis breaks and mends ceiling and floor.
  const ROOF = 306, CEIL = 320, UP_AT = 12, UP_MEND = 10, DOWN_AT = -4, DOWN_MEND = -2, ROTTEN = -45, LOW = 69;
  const ctx = canvas.getContext('2d');
  ctx.imageSmoothingEnabled = false;
  let target = 0, axis = 0, water = false, t = 0;
  // With still on nothing moves by itself: what breaks is broken, or mended, at once, and nothing falls, shakes or flashes.
  const since = () => still ? t - 10000 : t;

  function Rnd(seed) { let s = seed >>> 0; return () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return s / 4294967296; }; }
  const ease = x => { x = Math.min(1, Math.max(0, x)); return x * x * (3 - 2 * x); };
  const R = Math.round, ease01 = x => Math.min(1, Math.max(0, x));

  function scrollAt(a) {
    const ENTER = TH * 5 - VIEW / 2;
    if (a >= 0) return SCROLL0 * (1 - a / 100);
    if (a >= DEEP) return SCROLL0 + (ENTER - SCROLL0) * (a / DEEP);
    return ENTER + (COLH - VIEW - ENTER) * ((a - DEEP) / (-100 - DEEP));
  }
  function zoneAt(a) { if (a === 0) return 3; return Math.max(0, Math.min(5, Math.floor((scrollAt(a) + VIEW / 2) / TH))); }

  // ---- each picture's pixels, for the motion
  const pix = {};
  for (const [n, im] of Object.entries(pics)) {
    const c = document.createElement('canvas'); c.width = im.width; c.height = im.height;
    const g = c.getContext('2d', { willReadFrequently: true }); g.drawImage(im, 0, 0);
    pix[n] = g.getImageData(0, 0, im.width, im.height);
  }

  function flock(n, seed, y0, y1, v) {
    const r = Rnd(seed), o = [];
    for (let i = 0; i < n; i++) {
      const x = r() * TW, y = y0 + r() * (y1 - y0), speed = 0.6 + r() * 0.8, sign = r() < 0.5 ? -1 : 1;
      o.push({ x, y, v: v * speed * sign, p: r() * 10 });
    }
    return o;
  }
  const birds = flock(5, 7, 14, 70, 0.22), fish = flock(7, 13, 20, 80, 0.16), ufos = flock(2, 29, 18, 60, 0.1);
  const sats = flock(2, 41, 10, 70, 0.05), angels = flock(3, 53, 20, 70, 0.07), fish2 = flock(5, 67, 10, 80, 0.12);

  // ---- a sprite drawn moving: each form its own small motion, a pixel or so
  let shownRot = 0;
  const skinny = { land: 1, underwater: 1, hell: 1 };
  function eyesOf(key) {
    // The eyes: dark pixels inside the head (not its outline), found once.
    const d = pix[key]; if (!d) return [];
    if (d.eyes) return d.eyes;
    const out = [], w = d.width, A = (x, y) => (x < 0 || y < 0 || x >= w || y >= d.height) ? 0 : d.data[(y * w + x) * 4 + 3];
    for (let y = 3; y < 12; y++) for (let x = 1; x < w - 1; x++) {
      const i = (y * w + x) * 4, dark = d.data[i] + d.data[i + 1] + d.data[i + 2] < 140;
      if (dark && A(x, y) > 200 && A(x - 1, y) > 200 && A(x + 1, y) > 200 && A(x, y - 1) > 200 && A(x, y + 1) > 200) {
        const j = ((y - 1) * w + x) * 4; out.push([x, y, `rgb(${d.data[j]},${d.data[j + 1]},${d.data[j + 2]})`]);
      }
    }
    return (d.eyes = out);
  }
  function drawFigure(key, x, y, idle, white) {
    const im = pics[key]; if (!im) return;
    const w = im.width, h = im.height;
    const tmp = drawFigure.c || (drawFigure.c = document.createElement('canvas'));
    tmp.width = w + 4; tmp.height = h + 4;
    const g = tmp.getContext('2d'); g.imageSmoothingEnabled = false; g.clearRect(0, 0, tmp.width, tmp.height);
    const base = key.slice(5).replace(/2$/, '');
    let dy = 0;
    if (!idle) g.drawImage(im, 2, 2);
    else if (base === 'deepsea') g.drawImage(im, 2, 2);      // his wings are two pictures (D-155)
    else if (base === 'underwater') {
      // The tail or the tentacles sway, row by row, below the waist; the sea god also bobs.
      const waist = 17;
      g.drawImage(im, 0, 0, w, waist, 2, 2, w, waist);
      for (let r = waist; r < h; r++) g.drawImage(im, 0, r, w, 1, 2 + R(Math.sin(t / 9 + r / 3) * ((r - waist) / (h - waist)) * 1.6), 2 + r, w, 1);
    } else if (base === 'rotting' && shownRot < 0.9) {
      // Rotting: a slow sway from the waist, and now and then the head drops to one side.
      const sway = R(Math.sin(t / 34) * 0.9 * Math.min(1, shownRot * 4)), loll = shownRot > 0.25 && t % 260 > 215 ? 1 : 0;
      g.drawImage(im, 0, 20, w, h - 20, 2, 22, w, h - 20);
      g.drawImage(im, 0, 11, w, 9, 2 + sway, 13, w, 9);
      g.drawImage(im, 0, 0, w, 11, 2 + sway + loll, 2 + loll, w, 11);
    } else if (base === 'rotting') {
      // Bones: every couple of seconds a rattle, the upper body a pixel each way.
      const k = t % 140, jit = k < 10 ? (k % 4 < 2 ? 1 : -1) : 0;
      g.drawImage(im, 0, h - 5, w, 5, 2, 2 + h - 5, w, 5);
      g.drawImage(im, 0, 0, w, h - 5, 2 + jit, 2, w, h - 5);
    } else if (skinny[base]) {
      // Standing: a breath, the body a pixel down and back while the feet stay put.
      const breath = (t % 110) < 55 ? 0 : 1;
      g.drawImage(im, 0, h - 4, w, 4, 2, 2 + h - 4, w, 4);
      g.drawImage(im, 0, 0, w, h - 4, 2, 2 + breath, w, h - 4);
      if (base === 'hell') {   // and the devil's tail flicks
        const flick = (t % 70) < 8;
        if (flick) g.drawImage(im, w - 5, h - 12, 5, 8, 3, 1 + h - 12, 5, 8);
      }
      if ((t % 200) > 192) { for (const [ex, ey, col] of eyesOf(key)) { g.fillStyle = col; g.fillRect(2 + ex, 2 + ey + breath, 1, 1); } }
    } else {
      // In the air: a slow bob of a pixel.
      g.drawImage(im, 2, 2);
      dy = R(Math.sin(t / 22));
      for (const [ex, ey, col] of ((t % 230) > 222 ? eyesOf(key) : [])) { g.fillStyle = col; g.fillRect(2 + ex, 2 + ey, 1, 1); }
    }
    if (white) { g.globalCompositeOperation = 'source-in'; g.fillStyle = '#fffbe8'; g.fillRect(0, 0, tmp.width, tmp.height); g.globalCompositeOperation = 'source-over'; }
    ctx.drawImage(tmp, R(x) - 2, R(y) - 2 + dy);
  }


  // ---- the change from one form to another
  let shownForm = null, change = null;
  const sparkCols = { hell: ['#fff4be', '#ffce60', '#e86020'], underground: ['#d8c8a8', '#8a7458', '#fff4be'],
    underwater: ['#a8fff0', '#60f0dc', '#ffffff'], deepsea: ['#60f0dc', '#ec78c8', '#a8fff0'],
    heaven: ['#ffffff', '#fff4be', '#ffce60'], space: ['#ffffff', '#b8c8ff', '#fff4be'], sky: ['#ffffff', '#fff4be', '#a8d8ff'],
    land: ['#ffffff', '#9ad860', '#fff4be'] };
  function startChange(from, to) {
    if (still) return;
    const r = Rnd(t * 7 + 1), sparks = [];
    for (let i = 0; i < 16; i++) { const an = r() * Math.PI * 2, sp = 0.6 + r() * 1.1; sparks.push({ an, sp, c: r() }); }
    change = { from, to, t0: t, sparks };
  }

  // ---- breaking through: the crust over Hell, its cracks, the hole and what falls
  let broken = false, holeOpen = false, debris = [], breakT = -999;
  const cracks = (() => {   // jagged cracks running out from the middle, the same every time
    const r = Rnd(91), out = [];
    for (let i = 0; i < 9; i++) {
      const dir = i % 2 ? 1 : -1, pts = []; let x = 80 + dir * (2 + r() * 4), y = CRUST + 1 + R(r() * 3);
      for (let k = 0; k < 6 + i * 2; k++) { pts.push([R(x), y]); x += dir * (1 + r() * 2.2); y = Math.max(CRUST, Math.min(CRUST + 5, y + R((r() - 0.5) * 2.4))); }
      out.push(pts);
    }
    return out;
  })();
  function crustRows(sy, press, shake) {
    // Six rows of dark rock with lava showing at the underside.
    for (let y = CRUST - 1; y <= CRUST + 6; y++) {
      const sy2 = y - sy; if (sy2 < -1 || sy2 > VIEW) continue;
      const r = Rnd(y * 13 + 5);
      for (let x = 0; x < TW; x++) {
        if (holeOpen && Math.abs(x - 80) < 11 + R((Rnd(x * 3 + y)() - 0.5) * 3)) continue;
        const v = r();
        ctx.fillStyle = y === CRUST + 6 ? (v < 0.5 ? '#e86020' : '#7a2810') : y === CRUST - 1 ? (v < 0.6 ? '#3a2a20' : '#281c14')
                      : v < 0.12 ? '#3a2a20' : v < 0.2 ? '#100a08' : '#1c1310';
        ctx.fillRect(x + shake, sy2, 1, 1);
      }
    }
    if (!holeOpen && press > 0) {
      const n = Math.ceil(press * cracks.length), glow = press > 0.75 && (t % 6 < 3) ? '#fff4be' : '#ffce60';
      for (let i = 0; i < n; i++) {
        const pts = cracks[i], len = Math.ceil(pts.length * Math.min(1, press * 1.4));
        for (let k = 0; k < len; k++) { ctx.fillStyle = k < 2 ? glow : '#e86020'; ctx.fillRect(pts[k][0] + shake, pts[k][1] - sy, 1, 1); }
      }
    }
  }

  // ---- one step, 60 a second
  function step() {
    if (still) axis = target;
    else {
      t++;
      axis += (target - axis) * 0.19;
      if (Math.abs(target - axis) < 0.05) axis = target;
      for (const l of [angels, ufos, sats, birds, fish, fish2]) for (const o of l) { o.x += o.v / 2; if (o.x < -20) o.x = TW + 12; if (o.x > TW + 20) o.x = -12; }
    }
    render();
  }

  // ---- rotting: the six stages, and the patches between one and the next (John, 2026-12-19)
  const STAGES = ['land', 'rot1', 'rot2', 'rot3', 'rot4', 'underground'];
  // Each pixel turns in its own time: soft noise about three pixels wide, so it goes in patches.
  const PATCH = (() => {
    const r = Rnd(19), N = 14, v = []; for (let i = 0; i < N * N; i++) v.push(r());
    const at = (x, y) => v[(y % N) * N + (x % N)], out = [];
    for (let y = 0; y < 29; y++) for (let x = 0; x < 20; x++) {
      const fx = x / 3, fy = y / 3, X = Math.floor(fx), Y = Math.floor(fy), u = ease(fx - X), w = ease(fy - Y);
      out.push((at(X, Y) * (1 - u) + at(X + 1, Y) * u) * (1 - w) + (at(X, Y + 1) * (1 - u) + at(X + 1, Y + 1) * u) * w);
    }
    const order = out.map((n, i) => [n, i]).sort((p, q2) => p[0] - q2[0]); order.forEach(([, i], k) => { out[i] = (k + 0.5) / order.length; });
    return out;
  })();
  let rotWas = -1, flakes = [];
  function rotted(amount, figX, figY, sy) {      // 0 the man, 1 the bones; redrawn only when it changes
    const c = pics.char_rotting || (pics.char_rotting = Object.assign(document.createElement('canvas'), { width: 20, height: 29 }));
    const step = R(amount * 200);
    if (step === rotWas) return;
    const g = c.getContext('2d'), out = g.createImageData(20, 29), s = step / 200 * 5, i0 = Math.min(4, Math.floor(s)), f = Math.max(0, (s - i0 - 0.3) / 0.7);
    const A = pix['char_' + STAGES[i0]], B = pix['char_' + STAGES[i0 + 1]], r = Rnd(t + 5), old = pix.char_rotting;
    for (let y = 0; y < 29; y++) for (let x = 0; x < 20; x++) {
      const next = PATCH[y * 20 + x] < f, from = next ? B : A, dx = (next ? i0 + 1 : i0) === 5 ? 1 : 0;     // the bones stand a pixel left in their own picture
      const i = (y * 20 + x) * 4, j = (y * from.width + x - dx) * 4;
      if (x - dx >= 0 && x - dx < from.width) for (let k = 0; k < 4; k++) out.data[i + k] = from.data[j + k];
      // What was there comes away, on the way down only.
      if (!still && old && step > rotWas && rotWas >= 0 && old.data[i + 3] && (old.data[i] !== out.data[i] || old.data[i + 1] !== out.data[i + 1]) && old.data[i] + old.data[i + 1] > 70 && r() < 0.3 && flakes.length < 24)
        flakes.push({ x: figX + x, y: figY + y + sy, vx: (r() - 0.5) * 0.5, vy: -0.2 * r(), c: `rgb(${old.data[i]},${old.data[i + 1]},${old.data[i + 2]})`, n: 40 });
    }
    g.putImageData(out, 0, 0); pix.char_rotting = out; rotWas = step;
  }

  // ---- the studio's ceiling and floor: cracking, breaking, mending
  const up = { open: false, at: -999, mend: -999 }, down = { open: false, at: -999, mend: -999 };
  const spokes = (seed, n, flat, dirs) => { const r = Rnd(seed), out = [];
    for (let i = 0; i < n; i++) { const an = dirs(i, r), pts = []; let x = 0, y = 0; for (let k = 0; k < 12; k++) { pts.push([R(x), R(y * flat)]); x += Math.cos(an) * 1.5 + (r() - 0.5) * 1.6; y += Math.sin(an) * 1.5 + (r() - 0.5) * 1.6; } out.push(pts); }
    return out; };
  const floorCracks = spokes(31, 9, 0.5, (i, r) => i / 9 * Math.PI * 2 + r() * 0.5), roofCracks = spokes(57, 7, 0.8, (i, r) => Math.PI + (i + 0.5) / 7 * Math.PI + (r() - 0.5) * 0.2);
  function crackArt(list, cx, cy, press, sy, colour, lo, hi) {
    ctx.fillStyle = colour;
    const n = Math.ceil(press * list.length);
    for (let i = 0; i < n; i++) for (let k = 0; k < Math.ceil(list[i].length * Math.min(1, press * 1.2)); k++) { const y = cy + list[i][k][1]; if (y >= lo && y < hi) ctx.fillRect(cx + list[i][k][0], y - sy, 1, 1); }
  }
  const hash = n => { n = Math.imul(n ^ (n >>> 15), 0x2c1b3c6d); n = Math.imul(n ^ (n >>> 12), 0x297a2d39); return ((n ^ (n >>> 15)) >>> 0) / 4294967296; };
  // Half the hole's width on a row: broken in steps two rows deep, each side its own.
  const half = (y, seed, side) => 10 + R(hash((y >> 1) * 97 + seed * 1009 + side * 7919) * 5);
  function brokenAway(s, y, seed, x) {      // whether a pixel of it is missing now: all at once when it breaks, back a few at a time as it mends
    if (Math.abs(x - 80) > half(y, seed, x < 80 ? 1 : 2)) return false;
    if (s.open) return true;
    const e = (t - s.mend) / 18; return e < 1 && hash((x >> 1) * 311 + (y >> 1) * 1733) > e;
  }
  function burst(y0, n, vy, cols, seed) { if (still) return; const r = Rnd(t + seed); for (let i = 0; i < n; i++) debris.push({ x: 69 + r() * 22, y: y0 + r() * 6, vx: (r() - 0.5) * 1.5, vy: vy * (0.4 + r()), c: cols[Math.floor(r() * cols.length)], s: r() < 0.5 ? 2 : 1, end: y0 + 90 }); }
  function studioArt(a, sy) {
    if (ROOF - sy < VIEW && CEIL - sy > -1 && (up.open || t - up.mend < 18)) for (let y = ROOF; y <= CEIL + 2; y++) for (let x = 64; x < 97; x++) if (brokenAway(up, y, 3, x))
      ctx.drawImage(pics.column_studio, x, ROOF - 1, 1, 1, x, y - sy, 1, 1);
    if (!up.open && a > 7) crackArt(roofCracks, 80, CEIL + 1, Math.min(1, (a - 7) / (UP_AT - 7)), sy, '#18141c', ROOF, CEIL + 2);
    if (down.open || t - down.mend < 18) { ctx.fillStyle = '#281c14'; for (let y = GROUND - 2; y < 410; y++) for (let x = 64; x < 97; x++) if (brokenAway(down, y, 7, x)) ctx.fillRect(x, y - sy, 1, 1); }
    if (!down.open && a < -1) crackArt(floorCracks, 80, GROUND, Math.min(1, (a + 1) / (DOWN_AT + 1)), sy, '#18141c', 374, 399);
  }
  function studioState(a) {
    if (water) { up.open = down.open = false; return; }
    if (!up.open && a >= UP_AT) { up.open = true; up.at = since(); burst(ROOF + 4, 18, -1.5, ['#787880', '#606068', '#ded6c8', '#9c9ca4'], 1); }
    if (up.open && a < UP_MEND) { up.open = false; up.mend = since(); }
    if (!down.open && a <= DOWN_AT) { down.open = true; down.at = since(); burst(GROUND, 16, -1.2, ['#a87044', '#7c4e2e', '#943438', '#848286'], 2); }
    if (down.open && a > DOWN_MEND) { down.open = false; down.mend = since(); }
  }
  const worms = [{ y: 432, ph: 0, v: 0.05, x: 20 }, { y: 470, ph: 2, v: -0.04, x: 120 }, { y: 500, ph: 4, v: 0.035, x: 60 }];
  function wormArt(sy) {
    for (const w of worms) {
      const hx = ((w.x + w.v * t) % 175 + 175) % 175 - 8, dir = Math.sign(w.v);
      const pathY = x => w.y + R(4 * Math.sin(x / 11 + w.ph));
      ctx.fillStyle = '#3a2a20';
      for (let s = 7; s < 26; s++) { const x = R(hx - dir * s); ctx.fillRect(x, pathY(x) - sy, 1, 1); ctx.fillRect(x, pathY(x) + 1 - sy, 1, 1); }
      for (let s = 6; s >= 0; s--) {
        const x = R(hx - dir * s), wig = (s > 0 && ((t >> 3) + s) % 4 === 0) ? -1 : 0;
        ctx.fillStyle = s === 0 ? '#f0a8a8' : s % 2 ? '#d07878' : '#b86060';
        ctx.fillRect(x, pathY(x) + wig - sy, 1, 1);
      }
    }
  }
  const JELLIES = [{ x: 28, y: 520 + 44, c: '#60f0dc', ph: 0 }, { x: 134, y: 520 + 60, c: '#ec78c8', ph: 0.45 }];
  function jellyArt(sy) {
    for (const j of JELLIES) {
      const p = (t / 150 + j.ph) % 1, squeeze = p < 0.18;
      const y = j.y - R(5 * (p < 0.18 ? p / 0.18 : 1 - (p - 0.18) / 0.82)) - sy, x = j.x + R(2 * Math.sin(t / 300 + j.ph * 9));
      const half = squeeze ? 3 : 4, tall = squeeze ? 4 : 3;
      ctx.fillStyle = j.c;
      for (let dx = -half; dx <= half; dx++) {
        const top = y - R(tall * Math.sqrt(Math.max(0, 1 - (dx / (half + 1)) ** 2)));
        ctx.fillRect(x + dx, top, 1, 1);
        if (Math.abs(dx) === half) for (let yy = top; yy <= y; yy++) ctx.fillRect(x + dx, yy, 1, 1);
      }
      ctx.fillStyle = '#289696';
      for (let dx = -3; dx <= 3; dx += 2) for (let s = 1; s < 8; s++) if ((s + dx) % 3) ctx.fillRect(x + dx + R(Math.sin(t / 20 + s / 2 + dx) * (s / 7) * 1.4), y + s + (squeeze ? 1 : 0), 1, 1);
    }
  }
  function render() {
    const a = axis, scrollY = scrollAt(a), sy = R(scrollY), idle = true, tf = 'poof', brk = !water;
    studioState(a);
    ctx.drawImage(pics[water ? 'column_water' : 'column_studio'], 0, -sy);

    const tt = t / 2;   // the plugin's frame count, for the flocks' wing beats
    const draw = (l, base, top) => { for (const o of l) { const y = top + o.y - sy; if (y > -20 && y < VIEW + 20) { const f = Math.floor(tt / 6 + o.p) % 2; ctx.drawImage(pics[base + '_' + f], R(o.x), R(y)); } } };
    draw(angels, 'npc_angel', 0); draw(ufos, 'npc_ufo', TH); draw(sats, 'npc_sat', TH); draw(birds, 'npc_bird', TH * 2);
    if (water) { draw(fish, 'npc_fish', TH * 4); draw(fish2, 'npc_fish', TH * 5); }
    if (water) jellyArt(sy); else { wormArt(sy); studioArt(a, sy); }

    // Breaking through, with a little give either way so a parked Axis never flickers.
    if (brk) {
      if (!broken && a <= DEEP) {
        broken = true; holeOpen = true; breakT = since();
        const r = Rnd(t + 3);
        if (!still) for (let i = 0; i < 22; i++) debris.push({ x: 70 + r() * 20, y: CRUST + r() * 5, vx: (r() - 0.5) * 1.6, vy: -0.4 - r() * 1.2, hot: r() < 0.35, end: CRUST + 80, s: r() < 0.5 ? 2 : 1 });
      }
      if (broken && a > DEEP + 2) broken = false;
      if (!broken) holeOpen = false;      // bones again, back on the crust, closed under him
    } else { broken = false; holeOpen = false; }

    // The figure, as the plugin places him, but held on the crust until it breaks.
    const stand = water ? GROUND - 9 : GROUND;
    let feet, under = false;
    if (a >= 0) feet = stand + (scrollY + VIEW / 2 + FIG / 2 - stand) * ease(a / 8);
    else {
      // Under the earth 11 pixels higher than the plugin has him, so his legs are seen; in water as it was.
      feet = stand + (scrollY + (water ? 80 : LOW) + FIG - stand) * ease(-a / 10);
      if (water) feet -= 12 * Math.sin(Math.PI * Math.min(1, -a / 10));
      under = water ? feet - FIG / 2 > GROUND : down.open;
    }
    let press = 0, shake = 0;
    if (!water) {
      // In the studio he is held by the ceiling, and by the floor, until each gives; then he goes to where he belongs.
      if (a > 0 && !up.open) { feet = Math.max(feet, CEIL + 1 + FIG); if (a > 10) shake = t % 4 < 2 ? 1 : 0; }
      if (a > 0 && up.open) { const e = Math.min(1, (t - up.at) / 16), held = CEIL + 1 + FIG; if (feet < held) feet = held + (feet - held) * e * e; }
      if (a < 0 && !down.open) { feet = GROUND; if (a < -2.5) shake = t % 4 < 2 ? 1 : 0; }
      if (a < 0 && down.open) { const e = t - down.at; feet = Math.min(feet, GROUND + 0.16 * e * e); }
    }
    if (brk && a < 0) {
      if (!broken) {
        if (feet > CRUST) { press = Math.min(1, (feet - CRUST) / (scrollAt(DEEP) + LOW + FIG - CRUST)); feet = CRUST; }
        if (press > 0.6) shake = (t % 4 < 2) ? 1 : 0;
      } else {
        const e = t - breakT;
        feet = Math.min(feet, CRUST + 0.09 * e * e);    // falling, then where he belongs
      }
    }
    if (water && a <= DEEP) feet = Math.min(feet, CRUST + 96);
    if (still) shake = 0;
    const zi = zoneAt(a), below = water ? 'underwater' : 'underground';
    const keys = ['heaven', 'space', 'sky', 'land', '', ''];
    let key = a < 0 ? (under ? below : 'land') : (zi >= 4 ? below : keys[zi]);
    if (!water && a > 0) key = !up.open ? 'land' : key === 'land' ? 'sky' : key;      // he changes as he breaks through
    if (brk ? broken : a <= DEEP) key = water ? 'deepsea' : 'hell';
    // Under the floor he is the man still, and rots as he goes down; no flash for it.
    const form = key === 'underground' ? 'land' : key, rot = key === 'underground' ? ease01((a - DOWN_AT) / (ROTTEN - DOWN_AT)) : 0;
    if (key === 'underground') { key = 'rotting'; rotted(rot, 70, R(feet) - FIG - sy, sy); } else if (key === 'land') rotWas = 0;
    if (key === 'deepsea') key = Math.floor(tt / 14) % 2 ? 'deepsea2' : 'deepsea';
    if (key === 'sky') key = Math.floor(tt / 10) % 2 ? 'sky2' : 'sky';
    const im = pics['char_' + key];
    shownRot = rot;
    const figY = feet - im.height - sy + (a >= 0 && key !== 'land' ? (im.height - FIG) / 2 : 0);

    if (shownForm !== null && form !== shownForm && tf !== 'cut') startChange(shownForm, form);
    shownForm = form;

    // The shaft, down to the crust when there is one.
    if (!water && down.open) {
      const top = R(409 - sy), bot = Math.min(R(figY) + im.height - 4, brk ? CRUST - sy : 1e9);
      ctx.fillStyle = '#281c14';
      for (let y = Math.max(top, -2); y < Math.min(bot, VIEW + 2); y++) { const r = Rnd(y * 7 + 3); const w = 11 + R((r() - 0.5) * 3); ctx.fillRect(80 - w, y, w * 2, 1); }
    }
    if (brk && CRUST - sy < VIEW + 2) crustRows(sy, press, shake);

    // Celestial fire.
    if (a > 2) {
      const r = Rnd(1 + Math.floor(tt / 4)), amt = a / 100, rad = 13 + amt * 34, cy = figY + im.height / 2, n = Math.floor(30 + amt * 170);
      for (let i = 0; i < n; i++) { const an = r() * 2 * Math.PI, d = rad * (0.55 + r() * 0.6), k = r();
        ctx.fillStyle = k < 0.3 ? '#fff4be' : k < 0.7 ? '#ffce60' : '#f89640'; ctx.fillRect(R(80 + Math.cos(an) * d * 0.8), R(cy + Math.sin(an) * d - amt * 4), 1, 1); }
    }

    // The figure, changing or not.
    const el = change ? t - change.t0 : 99;
    const x = 80 - im.width / 2 + shake;
    if (change && el < 24) {
      if (el < 5) drawFigure('char_' + (change.from === 'sky' ? 'sky' : change.from), 80 - pics['char_' + (change.from === 'sky' ? 'sky' : change.from)].width / 2, figY, false, true);
      else if (el < 9) drawFigure('char_' + key, x, figY, false, true);
      else drawFigure('char_' + key, x, figY, idle, false);
      if (tf === 'poof') {
        const cols = sparkCols[change.to] || sparkCols.land, cy = figY + im.height / 2;
        for (const s of change.sparks) { const d = 4 + s.sp * el * 0.9; if (el > 20 && s.c > 0.5) continue;
          ctx.fillStyle = cols[Math.floor(s.c * 3)]; ctx.fillRect(R(80 + Math.cos(s.an) * d), R(cy + Math.sin(s.an) * d * 0.8), 1, 1); }
      }
    } else { change = null; drawFigure('char_' + key, x, figY, idle, false); }

    // What has come away from him, and what fell from the ceiling, the floor and the crust.
    for (const f of flakes) { f.vy += 0.03; f.x += f.vx; f.y += f.vy; f.n--; ctx.fillStyle = f.c; ctx.fillRect(R(f.x), R(f.y - sy), 1, 1); }
    flakes = flakes.filter(f => f.n > 0); debris = debris.filter(d => d.y <= d.end);
    for (const d of debris) {
      d.vy += 0.06; d.x += d.vx; d.y += d.vy;
      const y = R(d.y - sy); if (d.y > d.end || y > VIEW) continue;
      ctx.fillStyle = d.c ? d.c : d.hot ? (t % 8 < 4 ? '#ffce60' : '#e86020') : '#3a2a20'; ctx.fillRect(R(d.x), y, d.s, d.s);
    }
    if (brk && broken && t - breakT < 4) { ctx.fillStyle = 'rgba(255,244,190,0.35)'; ctx.fillRect(0, 0, TW, VIEW); }

    // Hell's embers and the deep's lights, as the plugin draws them.
    const deepTop = TH * 5 - sy;
    if (deepTop < VIEW) {
      const r = Rnd(7);
      for (let i = 0; i < 26; i++) {
        const x0 = r() * TW, sp = 0.15 + r() * 0.35, ph = r() * 200, k = r();
        if (!water) { const y = deepTop + 90 - ((tt * sp + ph) % 90); if (y > deepTop) { ctx.fillStyle = k < 0.3 ? '#fff4be' : k < 0.7 ? '#ffce60' : '#e86020'; ctx.fillRect(R(x0 + 2 * Math.sin((tt + ph) / 17)), R(y), 1, 1); } }
        else if (i < 12 && Math.sin((tt + ph * 7) / 23) > -0.2) { const y = deepTop + 30 + ((ph + 40 * Math.sin((tt * sp + ph) / 90)) % 56 + 56) % 56; const xx = R((x0 + tt * sp * 0.2) % TW);
          if (Math.abs(xx - 80) > 14) { ctx.fillStyle = k < 0.75 ? '#60f0dc' : '#ec78c8'; ctx.fillRect(xx, R(y), 1, 1); } }
      }
    }
  }

  // The place in the middle of the picture, as the plugin names it.
  const names = ['Heaven', 'Space', 'Sky', 'Land'];
  return {
    to(a, w) { target = a; water = w; },
    step,
    get moving() { return axis !== target; },
    get place() { const z = zoneAt(target); return names[z] ?? (z === 4 ? (water ? 'Underwater' : 'Underground') : (water ? 'Deep Sea' : 'Underworld')); }
  };
}
