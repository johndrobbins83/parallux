// The WebAssembly engine against the native one, place by place, and how much of a computer it takes.
// node web-panel/tests/engine.test.mjs web-panel/dist/axis-engine.wasm <the native test's folder>
import fs from 'node:fs';
import { startEngine } from '../src/axis-engine.js';
const [, , wasm, dir] = process.argv, bytes = fs.readFileSync(wasm);
const read = (n) => { const b = fs.readFileSync(`${dir}/${n}.f32`); return new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)); };
const input = read('in'), N = 128, blocks = input.length / 2 / N;
let failed = 0;
for (const [name, axis, water] of [['land', 0, 0], ['sky', 0.33, 0], ['space', 0.66, 0], ['heaven', 1, 0], ['underground', -0.5, 0], ['underworld', -1, 0], ['underwater', -0.5, 1], ['deep-sea', -1, 1], ['sweep', null, 0]]) {
  const want = read(name), x = startEngine(bytes, 48000);
  x.pp_water(water);
  if (axis !== null) x.pp_axis(axis);
  x.pp_clear();
  const L = new Float32Array(x.memory.buffer, x.pp_left(), N), R = new Float32Array(x.memory.buffer, x.pp_right(), N);
  let off = 0, all = 0, bad = 0, spent = 0, worst = 0;
  for (let b = 0; b < blocks; ++b) {
    if (axis === null) x.pp_axis(Math.sin(2 * Math.PI * b / blocks));
    for (let i = 0; i < N; ++i) { L[i] = input[2 * (b * N + i)]; R[i] = input[2 * (b * N + i) + 1]; }
    x.pp_song(100, b * N / 48000 * 100 / 60);
    const t0 = performance.now();
    x.pp_process(N);
    const t = performance.now() - t0;
    spent += t; worst = Math.max(worst, t);
    for (let i = 0; i < N; ++i) for (const [c, k] of [[L, 0], [R, 1]]) {
      const w = want[2 * (b * N + i) + k], v = c[i];
      if (!Number.isFinite(v) || Math.abs(v) > 1) ++bad;
      off += (v - w) ** 2; all += w * w;
    }
  }
  const apart = 10 * Math.log10(off / all + 1e-20), load = spent / (blocks * N / 48000 * 1000);
  const ok = bad === 0 && apart < -40;
  if (!ok) ++failed;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name.padEnd(12)} ${apart.toFixed(0)} dB from native, ${(100 * load).toFixed(1)}% of real time, longest block ${worst.toFixed(2)} ms of 2.67`);
}
process.exit(failed ? 1 : 0);
