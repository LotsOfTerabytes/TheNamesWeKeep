#!/usr/bin/env node
// Trims and levels the performed lines, so they can be imported: Saved/Voices/takes/*.wav to Saved/Voices/lines/*.wav.
//
//   node tools/finish-voices.js [--sample]      --sample also cuts Saved/Voices/cast-sample.wav, one line or more each
//
// The takes come from tools/perform-voices.py, or from people: a recording saved as <line id>.wav in Saved/Voices/recorded
// (16-bit mono, any rate) replaces the performed one. Next step: UnrealEditor-Cmd TheNamesWeKeep.uproject -run=TNWKImportVoices
'use strict';
const fs = require('fs');
const path = require('path');
const voices = path.join(__dirname, '..', 'Saved', 'Voices');
const out = path.join(voices, 'lines');

function readWav(file) {
  const data = fs.readFileSync(file);
  let at = 12, rate = 0;
  while (at + 8 <= data.length) {
    const id = data.toString('ascii', at, at + 4), size = data.readUInt32LE(at + 4);
    if (id === 'fmt ') { rate = data.readUInt32LE(at + 12); if (data.readUInt16LE(at + 10) !== 1 || data.readUInt16LE(at + 22) !== 16) { throw new Error(`${path.basename(file)}: save it as 16-bit mono`); } }
    if (id === 'data') { const n = Math.min(size, data.length - at - 8) >> 1, s = new Float32Array(n); for (let i = 0; i < n; i++) { s[i] = data.readInt16LE(at + 8 + i * 2) / 32768; } return { rate, s }; }
    at += 8 + size + (size & 1);
  }
  throw new Error('no sound in ' + file);
}

function writeWav(file, rate, s) {
  const data = Buffer.alloc(44 + s.length * 2);
  data.write('RIFF', 0); data.writeUInt32LE(36 + s.length * 2, 4); data.write('WAVEfmt ', 8); data.writeUInt32LE(16, 16);
  data.writeUInt16LE(1, 20); data.writeUInt16LE(1, 22); data.writeUInt32LE(rate, 24); data.writeUInt32LE(rate * 2, 28); data.writeUInt16LE(2, 32); data.writeUInt16LE(16, 34);
  data.write('data', 36); data.writeUInt32LE(s.length * 2, 40);
  for (let i = 0; i < s.length; i++) { data.writeInt16LE(Math.round(Math.max(-1, Math.min(1, s[i])) * 32767), 44 + i * 2); }
  fs.writeFileSync(file, data);
}

/** Keeps the breath before and after, sets one loudness for everyone, and rounds off the odd peak. */
function finish({ rate, s }) {
  // Loudness in 10 ms steps, against the loudest: quiet speech stays, silence and hum go.
  const step = Math.round(rate / 100), level = [];
  for (let i = 0; i + step <= s.length; i += step) { let sum = 0; for (let k = i; k < i + step; k++) { sum += s[k] * s[k]; } level.push(Math.sqrt(sum / step)); }
  const top = level.slice().sort((a, b) => b - a)[Math.floor(level.length * 0.05)] || 1;
  const first = level.findIndex((v) => v > top * 0.035);
  let last = level.length - 1;
  while (last > first && level[last] < top * 0.03) { last--; }
  const r = s.slice(Math.max(0, (first - 8) * step), Math.min(s.length, (last + 18) * step));
  let sum = 0, count = 0;
  for (const v of level) { if (v > top * 0.2) { sum += v * v; count++; } }
  const gain = 0.105 / Math.sqrt(sum / Math.max(1, count));
  const fade = Math.round(rate * 0.02);
  for (let i = 0; i < r.length; i++) {
    const v = r[i] * gain, m = Math.abs(v);
    r[i] = (m > 0.6 ? Math.sign(v) * (0.6 + 0.3 * Math.tanh((m - 0.6) / 0.3)) : v) * Math.min(1, i / fade, (r.length - 1 - i) / fade);
  }
  return r;
}

const lines = JSON.parse(fs.readFileSync(path.join(voices, '..', 'Dialogue', 'lines.json'), 'utf8')).lines;
const known = new Map(Object.values(lines).map((line) => [line.id, line]));
const from = new Map();
for (const folder of ['takes', 'recorded']) {
  const dir = path.join(voices, folder);
  if (!fs.existsSync(dir)) { continue; }
  for (const file of fs.readdirSync(dir).filter((name) => name.endsWith('.wav'))) {
    const id = file.slice(0, -4).toLowerCase();
    if (known.has(id)) { from.set(id, path.join(dir, file)); } else { console.log(`${folder}/${file}: no line has that name, left out`); }
  }
}
fs.mkdirSync(out, { recursive: true });
let seconds = 0;
const slow = [], fast = [];
for (const [id, file] of from) {
  const wav = readWav(file), s = finish(wav), long = s.length / wav.rate, pace = known.get(id).subtitle.split(/\s+/).length / long;
  writeWav(path.join(out, id + '.wav'), wav.rate, s);
  seconds += long;
  if (pace < 1.2) { slow.push(`${id} ${long.toFixed(1)} s "${known.get(id).subtitle}"`); }
  if (pace > 5.5) { fast.push(`${id} ${long.toFixed(1)} s "${known.get(id).subtitle}"`); }
}
console.log(`${from.size} lines, ${seconds.toFixed(0)} seconds`);
if (slow.length) { console.log('Worth a listen, slow:\n  ' + slow.join('\n  ')); }
if (fast.length) { console.log('Worth a listen, fast:\n  ' + fast.join('\n  ')); }

if (process.argv.includes('--sample')) {
  const parts = [];
  let rate = 24000;
  for (const id of ['p01_nell_0040', 'p01_amos_0040', 'p01_silas_0010', 'p01_tom_0020', 'p01_bea_0010', 'p01_june_0010', 'p01_rosa_0040', 'p01_amos_0190', 'p01_rosa_0050', 'p01_tom_0030', 'p02_nathan_0010', 'p02_road_man_0010', 'p02_amos_0030', 'p02_1891_amos_0010', 'p02_1891_harker_0020']) {
    if (!from.has(id)) { continue; }
    const wav = readWav(path.join(out, id + '.wav'));
    rate = wav.rate;
    parts.push(wav.s, new Float32Array(Math.round(rate * 0.45)));
  }
  const all = new Float32Array(parts.reduce((n, p) => n + p.length, 0));
  let at = 0;
  for (const p of parts) { all.set(p, at); at += p.length; }
  writeWav(path.join(voices, 'cast-sample.wav'), rate, all);
}
