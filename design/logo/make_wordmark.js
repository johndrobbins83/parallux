// The Parallux wordmark as outlines: the swelling, glossy orange PARALLUX that John shaped on the
// wireframe's front panel, rebuilt on Archivo Black (SIL OFL 1.1, design/fonts/archivoblack) so the
// shapes are ours to ship. Italic is a 12 degree slant. Writes SVGs next to this file:
//   parallux-wordmark.svg       full colour, transparent
//   parallux-wordmark-flat.svg  one colour (orange), no outline or gloss, for small or printed uses
//   parallux-icon.svg           the P on a dark tile, for 48 px and up
//   parallux-icon-small.svg     the same, simplified for 16-32 px
// Run: npm install, then node make_wordmark.js
const fs = require('fs'), path = require('path'), opentype = require('opentype.js');
const font = opentype.loadSync(path.join(__dirname, '../fonts/archivoblack/ArchivoBlack-Regular.ttf'));
const SLANT = Math.tan(12 * Math.PI / 180), ORANGE = ['#ffd08a', '#f0862c', '#9c4410'], INK = '#141418';
const f1 = (v) => +v.toFixed(1);

// One glyph, centred on x = 0, baseline at y = 0, slanted.
function glyph(ch, size) {
  const adv = font.charToGlyph(ch).advanceWidth * size / font.unitsPerEm, p = font.getPath(ch, -adv / 2, 0, size);
  for (const c of p.commands) for (const [kx, ky] of [['x', 'y'], ['x1', 'y1'], ['x2', 'y2']]) if (c[kx] !== undefined) c[kx] -= c[ky] * SLANT;
  return { d: p.toPathData(1), adv };
}

// The letters swell towards the middle and sit centred on one line, as on the panel.
function wordmark(size, opts = {}) {
  const word = 'PARALLUX', n = word.length, out = [], defs = [];
  const sc = [...word].map((_, i) => { const u = (i - (n - 1) / 2) / ((n - 1) / 2); return 0.86 + 0.5 * (1 - u * u); });
  const gl = [...word].map((ch, i) => glyph(ch, size * sc[i])), w = gl.map((g) => g.adv * 0.92), total = w.reduce((a, b) => a + b, 0);
  const stroke = size * 7 / 30, pad = stroke + size * 0.2, H = size * 1.36 * 1.0 + 2 * pad;
  let x = pad + size * 0.12;
  gl.forEach((g, i) => {
    const s = size * sc[i], lx = x + w[i] / 2, ly = H / 2 + s * 0.36 - size * 0.02;
    const t = 'translate(' + f1(lx) + ' ' + f1(ly) + ')';
    if (opts.flat) out.push('<path transform="' + t + '" d="' + g.d + '" fill="' + opts.flat + '"/>');
    else {
      defs.push('<linearGradient id="f' + i + '" gradientUnits="userSpaceOnUse" x1="0" y1="' + f1(-s * 0.8) + '" x2="0" y2="0"><stop offset="0" stop-color="' + ORANGE[0] + '"/><stop offset="0.45" stop-color="' + ORANGE[1] + '"/><stop offset="1" stop-color="' + ORANGE[2] + '"/></linearGradient>');
      defs.push('<clipPath id="c' + i + '"><rect x="' + f1(-s) + '" y="' + f1(-s * 0.78) + '" width="' + f1(2 * s) + '" height="' + f1(s * 0.28) + '"/></clipPath>');
      out.push('<g transform="' + t + '"><path transform="translate(' + f1(size / 30) + ' ' + f1(2 * size / 30) + ')" d="' + g.d + '" fill="' + INK + '" stroke="' + INK + '" stroke-width="' + f1(stroke) + '" stroke-linejoin="round"/>' +
        '<path d="' + g.d + '" fill="url(#f' + i + ')"/><path d="' + g.d + '" fill="#ffffff" fill-opacity="0.55" clip-path="url(#c' + i + ')"/></g>');
    }
    x += w[i];
  });
  const W = x + pad + size * 0.12;
  return { W: Math.ceil(W), H: Math.ceil(H), body: (defs.length ? '<defs>' + defs.join('') + '</defs>' : '') + out.join('') };
}
const svg = (W, H, body, title) => '<svg xmlns="http://www.w3.org/2000/svg" width="' + W + '" height="' + H + '" viewBox="0 0 ' + W + ' ' + H + '" role="img" aria-label="' + title + '"><title>' + title + '</title>' + body + '</svg>\n';

const full = wordmark(200), flat = wordmark(200, { flat: '#f0862c' });
fs.writeFileSync(path.join(__dirname, 'parallux-wordmark.svg'), svg(full.W, full.H, full.body, 'Parallux'));
fs.writeFileSync(path.join(__dirname, 'parallux-wordmark-flat.svg'), svg(flat.W, flat.H, flat.body, 'Parallux'));

// The icon: the wordmark's P on a tile of the shell's black, with the panel's light rim.
function icon(small) {
  const S = 256, g = glyph('P', small ? 292 : 220), stroke = small ? 12 : 22, cx = S / 2 + (small ? -12 : 10), by = S / 2 + (small ? 102 : 78);
  const tile = '<defs><linearGradient id="t" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3a3a40"/><stop offset="1" stop-color="#16161a"/></linearGradient>' +
    '<linearGradient id="f" gradientUnits="userSpaceOnUse" x1="0" y1="-176" x2="0" y2="0"><stop offset="0" stop-color="' + ORANGE[0] + '"/><stop offset="0.45" stop-color="' + ORANGE[1] + '"/><stop offset="1" stop-color="' + ORANGE[2] + '"/></linearGradient>' +
    '<clipPath id="c"><rect x="-200" y="-172" width="400" height="62"/></clipPath></defs>' +
    (small ? '<rect width="256" height="256" rx="44" fill="url(#t)"/>' : '<rect x="4" y="4" width="248" height="248" rx="52" fill="url(#t)"/>') + (small ? '' : '<rect x="10" y="10" width="236" height="236" rx="46" fill="none" stroke="#ffffff" stroke-opacity="0.10" stroke-width="3"/>');
  const t = 'translate(' + cx + ' ' + by + ')';
  const letter = '<g transform="' + t + '"><path transform="translate(' + (small ? 4 : 7) + ' ' + (small ? 6 : 12) + ')" d="' + g.d + '" fill="' + INK + '" stroke="' + INK + '" stroke-width="' + stroke + '" stroke-linejoin="round"/>' +
    '<path d="' + g.d + '" fill="' + (small ? ORANGE[1] : 'url(#f)') + '"/>' + (small ? '' : '<path d="' + g.d + '" fill="#ffffff" fill-opacity="0.55" clip-path="url(#c)"/>') + '</g>';
  return svg(S, S, tile + letter, 'Parallux');
}
fs.writeFileSync(path.join(__dirname, 'parallux-icon.svg'), icon(false));
fs.writeFileSync(path.join(__dirname, 'parallux-icon-small.svg'), icon(true));
console.log('wordmark', full.W, 'x', full.H);
