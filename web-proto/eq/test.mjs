// The WebAssembly engine against the native one (test.cpp's six bands, 60 below Land), and what it takes.
// node web-proto/eq/test.mjs <eq.wasm> <the native test's folder>
import fs from 'node:fs';
const [, , wasm, dir] = process.argv, module = new WebAssembly.Module(fs.readFileSync(wasm)), imports = {};
for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ??= {})[i.name] = () => 52;
const x = new WebAssembly.Instance(module, imports).exports;
x._initialize?.();
const read = (n) => { const b = fs.readFileSync(`${dir}/${n}.f32`); return new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)); };
const input = read('in'), want = read('six'), N = 128, blocks = Math.floor(input.length / 2 / N);
x.eq_init(48000); x.eq_place(-0.6, 0);
[[60, 0, 1], [150, 6, 1], [420, -5, 1.5], [2600, 4, 0.8], [7000, -4, 1], [14000, 0, 1]].forEach((b, i) => x.eq_band(i, 1, ...b, 1));
x.eq_clear();
const L = new Float32Array(x.memory.buffer, x.eq_left(), N), R = new Float32Array(x.memory.buffer, x.eq_right(), N);
let off = 0, all = 0, bad = 0, spent = 0;
for (let b = 0; b < blocks; ++b) {
  if (b * N === 96000) x.eq_band(3, 1, 900, -9, 0.4, 1);
  for (let i = 0; i < N; ++i) { L[i] = input[2 * (b * N + i)]; R[i] = input[2 * (b * N + i) + 1]; }
  x.eq_song(100, b * N / 48000 * 100 / 60);
  const t0 = performance.now(); x.eq_process(N); spent += performance.now() - t0;
  for (let i = 0; i < N; ++i) for (const [c, k] of [[L, 0], [R, 1]]) { const w = want[2 * (b * N + i) + k], v = c[i]; if (!Number.isFinite(v) || Math.abs(v) > 1) ++bad; off += (v - w) ** 2; all += w * w; }
}
const apart = 10 * Math.log10(off / all + 1e-20), ok = bad === 0 && apart < -40;
console.log(`${ok ? 'ok' : 'FAIL'}: ${apart.toFixed(0)} dB from native, ${(spent / (blocks * N / 48000) / 10).toFixed(1)}% of real time`);
process.exit(ok ? 0 : 1);
