// The WebAssembly engine against the native one (test.cpp's four envelopes), and what it takes.
// node web-proto/envelope/test.mjs <envelope.wasm> <the native test's folder>
import fs from 'node:fs';
const [, , wasm, dir] = process.argv, module = new WebAssembly.Module(fs.readFileSync(wasm)), imports = {};
for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ??= {})[i.name] = () => 52;
const x = new WebAssembly.Instance(module, imports).exports;
x._initialize?.();
const read = (n) => { const b = fs.readFileSync(`${dir}/${n}.f32`); return new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)); };
const text = (p) => { const m = new Uint8Array(x.memory.buffer); let e = p; while (m[e]) ++e; return Buffer.from(m.slice(p, e)).toString(); };
const input = read('in'), want = read('four'), N = 128, blocks = Math.floor(input.length / 2 / N);
x.ev_init(48000);
const id = (s) => { for (let k = 0; k < x.ev_knobs(); ++k) if (text(x.ev_knob_text(k, 0)) === s) return k; throw new Error(s); };
const shape = (n, k, amount, pts, hold, held) => { x.ev_env(n, id(k), amount, pts.length + 1, hold, held); pts.forEach((p, i) => x.ev_point(n, i + 1, ...p)); x.ev_done(n); };
x.ev_base(id('delay'), 30); x.ev_base(id('send'), 20);
shape(0, 'axis', 1, [[200, 1, 0.3], [300, 0.2, -0.3], [200, 0, 0]], 1, 0);
shape(1, 'below.cutoff', 0.5, [[50, 1, 0], [200, 0, 0.4]], 1, 0);
shape(2, 'pan', -0.4, [[20, 1, 0], [400, 0, 0.4]], 1, 0);
shape(3, 'delay.feedback', 0.6, [[100, 1, 0], [300, 0, 0]], 1, 0);
x.ev_clear();
const L = new Float32Array(x.memory.buffer, x.ev_left(), N), R = new Float32Array(x.memory.buffer, x.ev_right(), N);
let off = 0, all = 0, bad = 0, spent = 0;
for (let b = 0; b < blocks; ++b) {
  if (b * N % 24064 === 0) { x.ev_hand(1); x.ev_hand(0); }
  for (let i = 0; i < N; ++i) { L[i] = input[2 * (b * N + i)]; R[i] = input[2 * (b * N + i) + 1]; }
  x.ev_song(100, b * N / 48000 * 100 / 60);
  const t0 = performance.now(); x.ev_process(N); spent += performance.now() - t0;
  for (let i = 0; i < N; ++i) for (const [c, k] of [[L, 0], [R, 1]]) { const w = want[2 * (b * N + i) + k], v = c[i]; if (!Number.isFinite(v) || Math.abs(v) > 1) ++bad; off += (v - w) ** 2; all += w * w; }
}
const apart = 10 * Math.log10(off / all + 1e-20), ok = bad === 0 && apart < -40;
console.log(`${ok ? 'ok' : 'FAIL'}: ${apart.toFixed(0)} dB from native, ${(spent / (blocks * N / 48000) / 10).toFixed(1)}% of real time`);
process.exit(ok ? 0 : 1);
