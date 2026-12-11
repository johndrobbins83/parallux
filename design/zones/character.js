// The figure's motion study (John's notes, 2026-12-11): embeds the art into character_tpl.html
// and writes web-proto/character.html, one self-contained page.   node character.js
'use strict';
const fs = require('fs'), path = require('path');
const here = __dirname, names = ['column_earth_x1', 'column_water_x1'];
for (const c of ['land', 'sky', 'sky2', 'space', 'heaven', 'underground', 'underwater', 'hell', 'deepsea']) names.push(`char_${c}_x1`);
for (const n of ['angel', 'bird', 'fish', 'sat', 'ufo']) for (const f of [0, 1]) names.push(`npc_${n}_${f}`);
const img = {};
for (const n of names) img[n.replace(/_x1$/, '')] = 'data:image/png;base64,' + fs.readFileSync(path.join(here, n + '.png')).toString('base64');
const out = fs.readFileSync(path.join(here, 'character_tpl.html'), 'utf8').replace('__IMAGES__', JSON.stringify(img));
fs.writeFileSync(path.join(here, '..', '..', 'web-proto', 'character.html'), out);
console.log('web-proto/character.html', out.length, 'bytes');
