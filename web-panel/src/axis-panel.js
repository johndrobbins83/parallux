// <axis-panel>: Parallux's Axis to play on a web page, with the plugin's own sound and its pixel world (README.md).
//   <axis-panel clips="/audio/parallux/"></axis-panel>
// clips: where recordings of each loop at each place are (vocal-heaven.mp3 ...), for a device too slow for the real thing.
// loops.json lists the loops.

import { makeWorld } from './world.js';

const file = (name) => new URL(name, import.meta.url).href;
const get = async (url) => { const r = await fetch(url); if (!r.ok) throw new Error(`${url}: ${r.status}`); return r; };

// The places, where the Axis goes when one is pressed, and what is said of each. id: its recording.
const UP = [
  { id: 'heaven', at: 100, name: 'Heaven', says: 'As wide, far and luminous as it goes.' },
  { id: 'space', at: 66, name: 'Space', says: 'Wide, distant and spacious.' },
  { id: 'sky', at: 33, name: 'Sky', says: 'Wider and more open.' },
  { id: 'dry', at: 0, name: 'Land', says: 'Untouched: the sound as it came in.' }
];
const EARTH = [{ id: 'underground', at: -50, name: 'Underground', says: 'Muffled, as if through the floor.' }, { id: 'underworld', at: -100, name: 'Underworld', says: 'The bottom: dark, heavy, vast.' }];
const WATER = [{ id: 'underwater', at: -50, name: 'Underwater', says: 'Dark and swimming, under the surface.' }, { id: 'deep-sea', at: -100, name: 'Deep Sea', says: 'The bottom of the sea, slowly breathing.' }];
const places = (water) => [...UP, ...(water ? WATER : EARTH)];

let art; // the world's pictures, once for the page
const loadArt = () => art ??= (async () => {
  const list = await (await get(file('world-art.json'))).json(), pics = {};
  await Promise.all(Object.entries(list).map(async ([n, src]) => { const im = new Image(); im.src = src; await im.decode(); pics[n] = im; }));
  return pics;
})().catch((e) => { art = undefined; throw e; });

const css = `
:host { --gold:#f59020; --lift:#ffb25c; --ink:#f2f0ea; --soft:#aaa89f; display:block; color:var(--ink);
  font:400 16px/1.45 var(--axis-font, system-ui, sans-serif); }
* { box-sizing:border-box; }
[hidden] { display:none !important; }
/* Laid out as the plugin is: the Axis on the left, the world, the buttons on the right; the loops along the bottom */
.panel { display:grid; grid-template:"axis screen pad" auto "axis says pad" auto "loops loops loops" auto / 172px minmax(0,1fr) 164px; gap:14px 20px;
  background:linear-gradient(#3a3a3f,#29292d 45%,#1e1e21); border:1px solid #4b4b52; border-radius:26px; padding:22px; box-shadow:inset 0 1px 0 #ffffff1f, 0 18px 40px #0008; }
.screen { grid-area:screen; position:relative; border:4px solid #e9e8f2; border-radius:12px; background:#000; overflow:hidden; aspect-ratio:160/104; }
canvas { display:block; width:100%; height:100%; image-rendering:pixelated; }
button { font-family:inherit; font-size:14px; font-weight:700; line-height:1; color:var(--ink); background:none; border:0; padding:0; cursor:pointer; -webkit-tap-highlight-color:transparent; touch-action:manipulation; }
button:disabled { opacity:.5; cursor:default; }
:focus-visible { outline:3px solid #fff; outline-offset:3px; }
h3, .label { margin:0; font-size:13px; line-height:1.2; font-weight:700; letter-spacing:.08em; text-transform:uppercase; text-shadow:0 1px 2px #000; }
.start { position:absolute; inset:0; margin:auto; width:92px; height:92px; border-radius:50%; display:grid; place-items:center; background:var(--gold); border:4px solid #0b0b0b; color:#0b0b0b; }
.start:hover { background:var(--lift); }
.says { grid-area:says; background:#000; border:3px solid #e9e8f2; border-radius:12px; padding:10px 16px; min-height:74px; }
.says div { display:flex; justify-content:space-between; gap:12px; font-weight:700; letter-spacing:.06em; text-transform:uppercase; }
.says .value { color:var(--lift); font-variant-numeric:tabular-nums; white-space:nowrap; }
.says p { margin:2px 0 0; color:#c3c6de; font-size:15px; }

.pad { grid-area:pad; display:flex; flex-direction:column; align-items:center; justify-content:space-between; gap:18px; padding:4px 0; }
.play { width:100%; max-width:164px; min-height:48px; border-radius:24px; font-size:15px; letter-spacing:.1em; text-transform:uppercase;
  background:linear-gradient(#66666f,#4a4a52 48%,#38383f 52%,#2c2c32); box-shadow:0 0 0 3px #17171a, 0 5px 8px #000a, inset 0 1px 0 #ffffff40; }
.play:hover { filter:brightness(1.15); }
.play:active { transform:translateY(2px); }
.under { width:100%; max-width:164px; display:block; text-align:center; border-radius:10px; }
.slot { display:block; position:relative; height:30px; margin:9px 0 8px; border-radius:15px; background:#101013; box-shadow:inset 0 2px 4px #000, 0 1px 0 #ffffff1a; }
.knob { position:absolute; top:-3px; left:0; width:50%; height:36px; border-radius:8px; background:linear-gradient(#92929b,#5b5b63 45%,#404047 55%,#606069); border:1px solid #0b0b0b; box-shadow:0 4px 7px #000a; transition:left .16s ease-out; }
.knob::before { content:""; position:absolute; inset:9px 0; margin:auto; width:26px; background:repeating-linear-gradient(90deg,#1d1d21 0 2px,#8b8b93 2px 3px,#0000 3px 6px); }
.under[aria-checked=true] .knob { left:50%; }
.sides { display:flex; font-size:13px; letter-spacing:.06em; text-transform:uppercase; color:var(--soft); }
.sides span { flex:1; }
.under[aria-checked=false] .sides :first-child, .under[aria-checked=true] .sides :last-child { color:var(--lift); }
.domes { display:flex; justify-content:space-between; gap:14px; width:100%; max-width:164px; }
.dome { flex:1; display:flex; flex-direction:column; align-items:center; gap:10px; border-radius:14px; }
.land { padding-top:20px; }
.random { padding-bottom:20px; }
.dome i { display:block; width:64px; height:64px; border-radius:50%; background:radial-gradient(circle at 36% 28%,#fff5e2 0 3%,#ffb25c 13%,#f59020 42%,#c0610a 78%,#9a4a04); box-shadow:0 0 0 5px #17171a, 0 0 0 6px #ffffff14, 0 7px 9px 3px #000a; }
.dome:hover i { filter:brightness(1.1); }
.dome:active i { transform:translateY(3px); box-shadow:0 0 0 5px #17171a, 0 0 0 6px #ffffff14, 0 2px 4px 3px #000a; }

.loops { grid-area:loops; display:grid; grid-template-columns:repeat(5,minmax(0,1fr)); gap:4px; padding:5px; border-radius:16px; background:#101013; box-shadow:inset 0 2px 5px #000, 0 1px 0 #ffffff1a; }
.loops button { min-height:46px; border-radius:11px; font-size:15px; color:#d6d4cc; }
.loops button:hover { background:#2b2b30; color:#fff; }
.loops button[aria-pressed=true] { background:linear-gradient(#ffa943,#ea8011); color:#0b0b0b; box-shadow:0 2px 4px #000a, inset 0 1px 0 #ffffff66; }

.axis { grid-area:axis; display:flex; flex-direction:column; gap:14px; }
.axis h3 { width:56px; margin-left:auto; text-align:center; font-size:15px; padding-top:4px; }
.rail { position:relative; flex:1; margin:16px 0; }
.track { position:absolute; right:0; top:-16px; bottom:-16px; width:56px; touch-action:none; cursor:ns-resize; border-radius:14px; }
.track::before { content:""; position:absolute; inset:6px 18px; background:#101013; border:1px solid #55555c; border-radius:10px; box-shadow:inset 0 2px 5px #000; }
.fill { position:absolute; left:25px; width:6px; background:var(--gold); }
.cap { position:absolute; left:2px; width:52px; height:34px; margin-top:-17px; border-radius:7px; border:1px solid #0b0b0b;
  background:linear-gradient(#92929b,#5b5b63 45%,#404047 55%,#606069); box-shadow:0 5px 9px #000b; }
.cap::before { content:""; position:absolute; inset:6px 9px; background:repeating-linear-gradient(#1d1d21 0 2px,#8b8b93 2px 3px,#0000 3px 5px); }
.cap::after { content:""; position:absolute; left:2px; right:2px; top:15px; height:2px; background:linear-gradient(90deg,var(--gold) 6px,#0000 6px calc(100% - 6px),var(--gold) calc(100% - 6px)); }
.place { position:absolute; right:58px; transform:translateY(-50%); min-height:40px; padding:0 17px 0 4px; border-radius:8px; color:var(--soft); font-size:12px; letter-spacing:.05em; text-transform:uppercase; white-space:nowrap; }
.place::after { content:""; position:absolute; right:0; top:50%; width:12px; height:2px; margin-top:-1px; background:#8a8a92; }
.place:hover { color:#fff; }
.place[aria-current=true] { color:var(--lift); }
.place[aria-current=true]::after { background:var(--lift); }
.problem { grid-column:1/-1; margin:0; color:#ffb4a8; font-weight:600; }
@media (max-width:760px) {
  .panel { grid-template:"screen screen" auto "says says" auto "axis pad" 300px "loops loops" auto / minmax(0,1fr) minmax(0,1fr); padding:14px; gap:12px; border-radius:22px; }
  .says { padding:8px 14px; min-height:68px; }
  .says p { font-size:14px; }
  .axis { width:100%; max-width:190px; gap:8px; }
  .pad { padding:4px 4px 6px; }
  .place { min-height:36px; font-size:11px; letter-spacing:.02em; }
  .loops { gap:2px; padding:4px; }
  .loops button { font-size:13px; }
}
@media (min-width:761px) and (max-width:960px) { .says { min-height:98px; } }      /* room for two lines, so nothing moves with the Axis */
@media (max-width:380px) {
  .panel { padding:12px; gap:12px 8px; grid-template-columns:minmax(0,1.12fr) minmax(0,1fr); }
  .says p { font-size:13px; letter-spacing:-.01em; }
  .loops button { font-size:12px; }
  .place { font-size:10.5px; letter-spacing:0; padding-left:0; }
  .label, .sides { font-size:12px; letter-spacing:.04em; }
  .domes { gap:10px; }
  .dome i { width:56px; height:56px; }
}
@media (max-width:345px) {
  .panel { padding:10px; gap:10px 6px; }
  .says { padding:8px 10px; }
  .says p { font-size:12px; }
  .loops button { font-size:11px; }
  .place { font-size:10px; right:54px; padding-right:12px; }
  .place::after { width:8px; }
  .label, .sides { font-size:11px; letter-spacing:0; }
  .pad { padding:4px 2px 6px; }
  .domes { gap:8px; }
  .dome i { width:48px; height:48px; }
}
@media (prefers-reduced-motion:reduce) { .knob { transition:none; } }
`;

let playing = null; // one panel at a time

class AxisPanel extends HTMLElement {
  connectedCallback() {
    if (!this.shadowRoot) this.build();
    if (this.ready) { this.run(); return; }
    // loaded when it's about to be seen, so the page opens as fast as without it
    this.watch = new IntersectionObserver((seen) => { if (seen.some((s) => s.isIntersecting)) { this.watch.disconnect(); this.load(); } }, { rootMargin: '400px' });
    this.watch.observe(this);
  }
  disconnectedCallback() {
    this.watch?.disconnect(); this.sight?.disconnect();
    cancelAnimationFrame(this.raf);
    this.stop();
    this.context?.close();
    this.context = this.sound = this.starting = null;
  }
  $(s) { return this.shadowRoot.querySelector(s); }
  problem(text) { const p = this.$('.problem'); p.textContent = text; p.hidden = !text; }

  build() {
    this.attachShadow({ mode: 'open' }).innerHTML = `<style>${css}</style><section class="panel" aria-label="Play Parallux's Axis">
      <div class="screen"><canvas width="160" height="104" role="img" aria-label="The pixel world: it follows the Axis, from Heaven to the Underworld or the Deep Sea"></canvas>
        <button class="start" type="button" aria-label="Play" disabled><svg viewBox="0 0 12 14" width="30" height="35" aria-hidden="true"><path d="M1.5 0l10.5 7-10.5 7z" fill="currentColor"/></svg></button></div>
      <div class="says"><div><span class="name"></span><span class="value"></span></div><p></p></div>
      <div class="axis"><h3>Axis</h3><div class="rail"><div class="names" role="group" aria-label="Go to a place"></div>
        <div class="track" role="slider" tabindex="0" aria-label="Axis" aria-orientation="vertical" aria-valuemin="-100" aria-valuemax="100"><div class="fill"></div><div class="cap"></div></div></div></div>
      <div class="pad"><button class="play" type="button" disabled>Play</button>
        <button class="under" type="button" role="switch" aria-checked="false" aria-label="Subterranean: Water instead of Earth"><span class="label">Subterranean</span><span class="slot"><span class="knob"></span></span><span class="sides"><span>Earth</span><span>Water</span></span></button>
        <div class="domes"><button class="dome land" type="button"><i></i><span class="label">Land</span></button><button class="dome random" type="button"><i></i><span class="label">Random</span></button></div></div>
      <div class="loops" role="group" aria-label="Loop"></div>
      <p class="problem" role="alert" hidden></p></section>`;
    this.axis = 0; this.water = false; this.loop = 0; this.buffers = new Map();
    this.$('.play').onclick = () => this.isPlaying ? this.stop() : this.play();
    this.$('.start').onclick = () => { this.play(); this.$('.play').focus({ preventScroll: true }); };
    this.$('.land').onclick = () => this.glide(0);
    this.$('.random').onclick = () => this.random();
    this.$('.under').onclick = () => this.setWater(!this.water);
    this.listenToTrack();
    this.names();
    this.show();
  }

  async load() {
    if (this.loading) return;
    this.loading = true;
    try {
      const [pics, loops] = await Promise.all([loadArt(), get(file('loops.json')).then((r) => r.json())]);
      this.still = matchMedia('(prefers-reduced-motion: reduce)').matches;
      this.world = makeWorld(this.$('canvas'), pics, { still: this.still });
      this.loops = loops;
    } catch (e) {
      console.error(e);
      this.loading = false;
      this.problem('The panel couldn’t load. Try reloading the page.');
      return;
    }
    this.loops.forEach((l, k) => {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = l.name; b.setAttribute('aria-pressed', k === 0);
      b.onclick = () => this.choose(k);
      this.$('.loops').append(b);
    });
    this.$('.play').disabled = this.$('.start').disabled = false;
    this.ready = true;
    this.run();
  }

  // ---- the picture: 60 steps a second however fast the screen is, and none while it's out of sight
  run() {
    this.sight = new IntersectionObserver((seen) => { this.seen = seen.at(-1).isIntersecting; if (!this.seen) this.stop(); });      // nothing plays off screen
    this.sight.observe(this);
    let last = performance.now(), owed = 0;
    this.world.to(this.axis, this.water);
    this.world.step();
    const frame = (now) => {
      this.raf = requestAnimationFrame(frame);
      this.moveGlide(now);
      owed = Math.min(owed + (now - last) * 0.06, 4);
      last = now;
      if (!this.seen) { owed = 0; return; }
      for (; owed >= 1; owed--) this.world.step();
    };
    this.raf = requestAnimationFrame(frame);
  }

  // ---- the Axis
  set(a) {
    this.axis = Math.min(100, Math.max(-100, a));
    if (Math.abs(this.axis) < 0.5) this.axis = 0;
    this.world?.to(this.axis, this.water);
    this.sound?.move(this.axis, this.water);
    this.show();
  }
  // To a place, passing through what is between, as a hand would
  glide(to) {
    if (this.still) { this.gliding = null; this.set(to); return; }
    this.gliding = { from: this.axis, to, at: performance.now(), ms: 350 + 9 * Math.abs(to - this.axis) };
  }
  moveGlide(now) {
    const g = this.gliding;
    if (!g) return;
    const x = Math.min(1, Math.max(0, (now - g.at) / g.ms));
    if (x >= 1) this.gliding = null;
    this.set(g.from + (g.to - g.from) * x * x * (3 - 2 * x));
  }
  // Somewhere else on the Axis: a good way from here, and never so close to Land that nothing happens
  random() {
    let to;
    do { to = Math.round(Math.random() * 200 - 100); } while (Math.abs(to) < 20 || Math.abs(to - this.axis) < 40);
    if (to < 0) {
      const water = Math.random() < 0.5;
      if (this.axis >= 0) this.setWater(water);     // never the ground changed under him
    }
    this.glide(to);
  }
  setWater(on) {
    this.water = on;
    this.$('.under').setAttribute('aria-checked', on);
    this.names();
    this.set(this.axis);
  }
  names() {
    const box = this.$('.names');
    if (box.children.length === 0) for (let k = 0; k < 6; ++k) { const b = document.createElement('button'); b.type = 'button'; b.className = 'place'; box.append(b); }
    places(this.water).forEach((p, k) => {
      const b = box.children[k];
      b.textContent = p.name; b.style.top = `${50 - p.at / 2}%`;
      b.onclick = () => this.glide(p.at);
    });
  }
  show() {
    const a = this.axis, list = places(this.water), n = Math.round(a);
    // the place it is at, or nearest; Land only where Parallux leaves the sound alone
    const near = list.reduce((x, p) => (a !== 0 && p.at === 0) ? x : !x || Math.abs(p.at - a) < Math.abs(x.at - a) ? p : x, null);
    const here = a === 0 ? UP[3] : (Math.sign(near.at) === Math.sign(a) ? near : a > 0 ? UP[2] : list[4]);
    this.$('.name').textContent = here.name;
    this.$('.value').textContent = `Axis ${n > 0 ? '+' : n < 0 ? '−' : ''}${Math.abs(n)}`;
    this.$('.says p').textContent = here.says;
    [...this.$('.names').children].forEach((b, k) => b.setAttribute('aria-current', list[k] === here));
    const t = this.$('.track'), y = 50 - a / 2;
    // the track reaches 16 px past the rail at each end, so the cap can sit on the last place
    const at = (pc) => `calc(16px + (100% - 32px) * ${pc / 100})`;
    this.$('.cap').style.top = at(y);
    this.$('.fill').style.top = at(Math.min(50, y));
    this.$('.fill').style.height = `calc((100% - 32px) * ${Math.abs(y - 50) / 100})`;
    t.setAttribute('aria-valuenow', n);
    t.setAttribute('aria-valuetext', `${n}, ${here.name}`);
  }
  listenToTrack() {
    const t = this.$('.track');
    let grip = null;
    const where = (e) => { const r = t.getBoundingClientRect(); return 100 - 200 * (e.clientY - r.top - 16) / (r.height - 32); };
    t.onpointerdown = (e) => {
      if (e.button > 0) return;
      e.preventDefault();
      t.setPointerCapture(e.pointerId);
      t.focus({ preventScroll: true });
      const a = where(e);
      this.gliding = null;
      grip = Math.abs(a - this.axis) < 10 ? this.axis - a : 0;      // held by the cap it doesn't jump; elsewhere it comes to the finger
      if (grip === 0) this.glideOrSet(a);
    };
    t.onpointermove = (e) => { if (grip !== null) { this.gliding = null; let a = where(e) + grip; if (Math.abs(a) < 2.5) a = 0; this.set(a); } };
    t.onlostpointercapture = t.onpointerup = t.onpointercancel = () => { grip = null; };
    t.ondblclick = () => this.glide(0);
    t.onkeydown = (e) => {
      const a = this.gliding ? this.gliding.to : this.axis;
      const to = { ArrowUp: a + 2, ArrowRight: a + 2, ArrowDown: a - 2, ArrowLeft: a - 2, PageUp: a + 20, PageDown: a - 20, Home: 100, End: -100 }[e.key];
      if (to === undefined) return;
      e.preventDefault();
      this.gliding = null;
      this.set(to);
    };
  }
  glideOrSet(a) { this.set(Math.abs(a) < 2.5 ? 0 : a); }

  // ---- the sound
  async choose(k) {
    this.loop = k;
    [...this.$('.loops').children].forEach((b, j) => b.setAttribute('aria-pressed', j === k));
    if (!this.sound) return;
    try { await this.sound.loop(k); this.problem(''); } catch (e) { console.error(e); this.problem('That loop couldn’t load.'); }
  }
  // A loop as whole seconds of sound. Its MP3 holds the loop with a little of itself before and after, so whatever a browser
  // adds at the front, a loop's length from inside it repeats without a seam (README.md).
  loopSound(k) {
    const l = this.loops[k];
    if (!this.buffers.has(k)) this.buffers.set(k, (async () => {
      const b = await this.context.decodeAudioData(await (await get(file(l.src))).arrayBuffer()), length = Math.round(l.seconds * b.sampleRate), from = Math.round(0.2 * b.sampleRate), gain = 10 ** ((l.gainDb ?? 0) / 20);
      const side = (c) => b.getChannelData(Math.min(c, b.numberOfChannels - 1)).slice(from, from + length).map((x) => x * gain);
      return { left: side(0), right: side(1), beats: l.beats };
    })().catch((e) => { this.buffers.delete(k); throw e; }));
    return this.buffers.get(k);
  }
  play() {
    return this.starting ??= (async () => {
      try {
        this.context ??= new AudioContext({ latencyHint: 'interactive' });
        const awake = this.context.resume();      // in the press itself, or a phone stays silent
        this.sound ??= this.context.audioWorklet && window.WebAssembly && !this.hasAttribute('recorded') ? await this.live() : this.recorded();
        await this.sound.loop(this.loop);
        await awake;
        if (playing && playing !== this) playing.stop();
        playing = this;
        this.sound.move(this.axis, this.water);
        this.sound.play(true);
        this.isPlaying = true;
        this.problem('');
        this.playShown();
      } catch (e) { console.error(e); this.problem('The sound couldn’t start. Try again, or reload the page.'); }
      this.starting = null;
    })();
  }
  stop() {
    if (!this.isPlaying) return;
    this.sound?.play(false);
    this.isPlaying = false;
    if (playing === this) playing = null;
    this.playShown();
  }
  playShown() {
    this.$('.play').textContent = this.isPlaying ? 'Stop' : 'Play';
    this.$('.start').hidden = true;
  }

  // Parallux itself
  async live() {
    const [bytes] = await Promise.all([get(file('axis-engine.wasm')).then((r) => r.arrayBuffer()), this.context.audioWorklet.addModule(file('axis-engine.js'))]);
    const node = new AudioWorkletNode(this.context, 'axis-panel', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { bytes } });
    node.connect(this.context.destination);
    const tell = (m) => node.port.postMessage(m);
    node.port.onmessage = ({ data }) => { this.took = data.load; if (data.slow) this.fallBack(tell, node); };
    node.onprocessorerror = () => this.fallBack(tell, node);
    return {
      loop: async (k) => { const sound = await this.loopSound(k); if (this.loop === k) tell({ loop: sound }); },
      move: (a, water) => tell({ axis: a / 100, water }),
      play: (on) => tell({ play: on })
    };
  }
  // The device can't keep up: the recordings, from here on
  async fallBack(tell, node) {
    if (this.fellBack || !this.context) return;
    this.fellBack = true;
    console.warn('Parallux is too much for this device: playing recordings');
    tell({ close: true });
    node.disconnect();
    const on = this.isPlaying;
    this.sound = this.recorded();
    try { await this.sound.loop(this.loop); this.sound.move(this.axis, this.water); if (on && this.isPlaying) this.sound.play(true); } catch (e) { console.error(e); this.problem('The sound stopped. Try reloading the page.'); }
  }
  // Recordings of the loop at every place, all running together, the ones on either side of the Axis heard
  recorded() {
    const context = this.context, out = context.createGain(), base = new URL(this.getAttribute('clips') ?? 'clips/', document.baseURI).href;
    out.gain.value = 0;
    out.connect(context.destination);
    let voices = [], on = false, axis = this.axis, water = this.water;
    const mix = () => {
      for (const v of voices) {
        const ours = !(v.at < 0 && v.water !== water), side = [100, 66, 33, 0, -50, -100].filter((x) => x === 0 || x > 0 === axis > 0);
        const below = Math.max(...side.filter((x) => x <= axis), Math.min(...side)), above = Math.min(...side.filter((x) => x >= axis), Math.max(...side));
        const f = above === below ? 1 : (axis - below) / (above - below);
        const g = !ours ? 0 : v.at === below && v.at === above ? 1 : v.at === above ? Math.sin(f * Math.PI / 2) : v.at === below ? Math.cos(f * Math.PI / 2) : 0;
        v.gain.gain.setTargetAtTime(g, context.currentTime, 0.04);
      }
    };
    return {
      loop: async (k) => {
        const id = this.loops[k].id, list = [...UP, ...EARTH, ...WATER];
        const sounds = await Promise.all(list.map(async (p) => context.decodeAudioData(await (await get(`${base}${id}-${p.id}.mp3`)).arrayBuffer())));
        if (this.loop !== k) return;
        for (const v of voices) v.source.stop();
        const seconds = Math.min(...sounds.map((s) => s.duration)), at = context.currentTime + 0.05;
        voices = sounds.map((buffer, j) => {
          const source = new AudioBufferSourceNode(context, { buffer, loop: true, loopEnd: seconds }), gain = new GainNode(context, { gain: 0 });
          source.connect(gain).connect(out);
          source.start(at);
          return { source, gain, at: list[j].at, water: WATER.includes(list[j]) };
        });
        mix();
      },
      move: (a, w) => { axis = a; water = w; mix(); },
      play: (go) => { on = go; out.gain.setTargetAtTime(on ? 0.8 : 0, context.currentTime, 0.01); }
    };
  }
}
customElements.define('axis-panel', AxisPanel);
