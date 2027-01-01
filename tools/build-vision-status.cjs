// node tools/build-vision-status.cjs samples.json [--write] (see README.md)
// Offline only. Transcribe the numbers by eye; do not use the OCR's predictions
// to label the samples. Only the aggregated block counts belong in public/.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const target = path.resolve(__dirname, '../public/vision_new.js');
const {signature, statusCrop} = require(target);
const [manifest, option, ...extra] = process.argv.slice(2);
if (!manifest || (option && option !== '--write') || extra.length) {
    throw Error('Usage: node tools/build-vision-status.cjs samples.json [--write]');
}
const samples = JSON.parse(fs.readFileSync(manifest, 'utf8'));
if (!Array.isArray(samples) || !samples.length) throw Error('Expected a non-empty array of HUD samples');
const votes = new Map();

function collect({file, time, obs = time !== undefined, dx = 0, dy = 0, hp, mp}) {
    if (!file || ![hp,mp].every(n => Number.isInteger(n) && n >= 0 && n <= 999) ||
        (time !== undefined && (!Number.isFinite(time) || time < 0)) ||
        ![dx,dy].every(Number.isInteger)) throw Error(`Invalid sample: ${file}`);
    const {x,y,w,h} = obs ? statusCrop : {x:0,y:0,w:256,h:192};
    // A native screenshot can contain just the bottom screen or both screens stacked.
    const crop = obs ? `crop=${w}:${h}:${x}:${y}` : 'crop=256:192:0:ih-192';
    const seek = time === undefined ? [] : ['-ss', String(time)];
    const rgb = execFileSync('ffmpeg', ['-v','error','-nostdin', ...seek,
        '-i',path.resolve(path.dirname(manifest),file), '-frames:v','1','-vf',crop,
        '-pix_fmt','rgb24','-f','rawvideo','pipe:1']);
    if (rgb.length !== w*h*3) throw Error(`No complete frame: ${file} @ ${time ?? 0}`);
    const step = obs ? 3.75 : 1;
    function record(key, left, top, width, height) {
        const cols = new Uint16Array(12);
        for (let j=0; j<height; j++) for (let i=0; i<width; i++) {
            const sx = Math.floor((left+i+.5)*step) + (obs ? 960 : 0) - x + dx;
            const sy = Math.floor((top+j+.5)*step) - y + dy;
            if (sx<0 || sx>=w || sy<0 || sy>=h) throw Error(`Invalid sample offset: ${file}`);
            const k = (sy*w+sx)*3;
            if (rgb[k]+rgb[k+1] > 340) cols[i] |= 1 << j;
        }
        const feature = signature(cols,0,new Uint8Array(36)).join('');
        if (!votes.has(key)) votes.set(key,new Map());
        const counts = votes.get(key);
        counts.set(feature,(counts.get(feature) || 0)+1);
    }
    for (const [label,value,top] of [['HP',hp,35],['MP',mp,51]]) {
        record(label,12,top+2,12,6);
        const digits = String(value);
        for (let i=0; i<digits.length; i++) record(digits[i],56-10*(digits.length-1-i),top,6,8);
    }
}
for (const sample of samples) collect(sample);

// Select the most frequent complete signature, never a blend of shifted glyphs.
const keys = [...'0123456789','HP','MP'];
const features = {};
for (const key of keys) {
    if (!votes.has(key)) continue;
    const [first, second] = [...votes.get(key)].sort((a,b) => b[1]-a[1]);
    if (first[1] === second?.[1]) throw Error(`Tied signatures for ${key}; add another clear sample`);
    features[key] = first[0];
}
if (!option) {
    console.log(JSON.stringify(features,null,2));
} else {
    const missing = keys.filter(k => !features[k]);
    if (missing.length) throw Error(`Missing HUD samples: ${missing.join(', ')}`);
    for (const [i,key] of keys.entries()) {
        const a = features[key];
        if (!/[1-4]/.test(a)) throw Error(`Empty glyph: ${key}`);
        for (const other of keys.slice(0,i)) {
            const distance = [...a].reduce((d,n,j) => d+Math.abs(n-features[other][j]),0);
            if (distance < 3) throw Error(`Ambiguous signatures: ${key} and ${other}`);
        }
    }
    const lines = keys.map(k => `${k}:'${features[k]}'`);
    const table = (name, entries) => {
        const rows = [];
        for (let i=0; i<entries.length; i+=2) rows.push('        '+entries.slice(i,i+2).join(', '));
        return `    const ${name} = new BattleSet({\n${rows.join(',\n')}\n    });\n`;
    };
    const source = fs.readFileSync(target,'utf8');
    let next = source;
    for (const [name,entries] of [['statusDigits',lines.slice(0,10)],['statusLabels',lines.slice(10)]]) {
        const block = new RegExp(`^    const ${name} = new BattleSet\\(\\{[^{}]*\\}\\);\\n`, 'm');
        if (!block.test(next)) throw Error(`Cannot locate ${name}`);
        next = next.replace(block,table(name,entries));
    }
    if (next !== source) fs.writeFileSync(target,next);
    console.log(next === source ? 'HUD features unchanged' : `Updated ${target}`);
}
