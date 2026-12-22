// The Axis panel's engine: Parallux's own C++ as WebAssembly (axis-engine.wasm), and the loop player that feeds it. This one
// file is the page's library, the AudioWorklet module and what the test runs in Node, so they can't drift apart.

// Starts one copy of the engine from the .wasm file's bytes. Works on the audio thread (no fetch there).
export function startEngine(bytes, sampleRate) {
  const module = new WebAssembly.Module(bytes);
  // the C++ library asks for a few system calls the engine never makes (files, the clock): each answers "not here"
  const imports = {};
  for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ??= {})[i.name] = () => 52;
  const x = new WebAssembly.Instance(module, imports).exports;
  x._initialize?.();
  x.pp_init(sampleRate);
  return x;
}

// Plays a loop through Parallux. A change that would click (another loop, stop) fades out first, over 6 ms.
export class AxisPlayer {
  constructor(bytes, sampleRate) {
    this.rate = sampleRate;
    this.x = startEngine(bytes, sampleRate);
    this.loop = null;
    this.frame = 0;       // since the loop started: the song position never jumps back when it repeats
    this.playing = false;
    this.gain = 0;
    this.later = [];      // changes waiting for the fade
    this.volume = this.volumeNow = 0.8;
  }
  handle(m) {
    if (m.axis !== undefined) this.x.pp_axis(m.axis);
    if (m.water !== undefined) this.x.pp_water(m.water ? 1 : 0);
    if (m.volume !== undefined) this.volume = m.volume;
    if (m.loop) this.later.push(() => { this.loop = m.loop; this.frame = 0; });
    if (m.play !== undefined) this.later.push(() => { if (m.play && !this.playing) { this.frame = 0; this.x.pp_clear(); } this.playing = m.play; });
  }
  process(left, right) {
    const n = left.length, x = this.x;
    if (this.later.length > 0 && this.gain <= 0) for (const c of this.later.splice(0)) c();
    if (!this.loop || !this.playing) { left.fill(0); right.fill(0); this.gain = 0; return; }
    const { left: a, right: b, beats } = this.loop, length = a.length;
    const L = new Float32Array(x.memory.buffer, x.pp_left(), n), R = new Float32Array(x.memory.buffer, x.pp_right(), n);
    for (let i = 0; i < n; ++i) { const k = (this.frame + i) % length; L[i] = a[k]; R[i] = b[k]; }
    x.pp_song(beats * 60 * this.rate / length, this.frame * beats / length);
    x.pp_process(n);
    this.frame += n;
    const step = 1 / (0.006 * this.rate), to = this.later.length > 0 ? 0 : 1, glide = 1 - Math.exp(-1 / (0.01 * this.rate));
    for (let i = 0; i < n; ++i) {
      this.gain = to > this.gain ? Math.min(to, this.gain + step) : Math.max(to, this.gain - step);
      this.volumeNow += (this.volume - this.volumeNow) * glide;
      left[i] = L[i] * this.gain * this.volumeNow;
      right[i] = R[i] * this.gain * this.volumeNow;
    }
  }
}

if (typeof registerProcessor === 'function') {
  registerProcessor('axis-panel', class extends AudioWorkletProcessor {
    constructor({ processorOptions }) {
      super();
      this.player = new AxisPlayer(processorOptions.bytes, sampleRate);
      this.port.onmessage = (e) => { if (e.data.close) this.closed = true; else this.player.handle(e.data); };
      this.spare = new Float32Array(128);
      this.blocks = 0; this.spent = 0; this.over = 0;
    }
    process(inputs, [out]) {
      // How much of its time it takes. The clock here counts whole milliseconds, which is right on average over many blocks.
      const t0 = Date.now();
      this.player.process(out[0], out[1] ?? this.spare);
      if (this.player.playing) {
        this.spent += Date.now() - t0;
        if (++this.blocks * 128 >= sampleRate) {      // each second
          const load = this.spent / (this.blocks * 128 / sampleRate * 1000);
          this.over = load > 0.8 ? this.over + 1 : 0;
          this.port.postMessage({ load, slow: this.over >= 2 });
          this.blocks = this.spent = 0;
        }
      }
      return !this.closed;
    }
  });
}
