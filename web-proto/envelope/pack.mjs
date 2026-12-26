// Puts the test page together in one file that opens from a folder: web-proto/envelope.html. The engine, envelope.wasm,
// comes from GitHub (.github/workflows/web-proto.yml).
import fs from 'node:fs';
const here = new URL('.', import.meta.url), read = (p) => fs.readFileSync(new URL(p, here));
const loops = JSON.parse(read('../../web-panel/src/loops.json')).map((l) => ({ ...l, src: undefined, data: read('../../web-panel/' + l.src).toString('base64') }));
const page = read('page.html').toString().replace('@@WASM@@', () => read('envelope.wasm').toString('base64')).replace('@@LOOPS@@', () => JSON.stringify(loops));
fs.writeFileSync(new URL('../envelope.html', here), page);
console.log((page.length / 1e6).toFixed(1) + ' MB');
