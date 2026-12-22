#!/usr/bin/env node
// Makes the early playable's temporary spoken lines on this computer. Nothing is sent anywhere.
//
//   node tools/generate-voices.js [--only p01,p02,c1_01] [--force]
//
// Reads Saved/Dialogue/lines.json (node tools/import-screenplay.js) and tools/voice-cast.json, runs the free Kokoro voice
// model through sherpa-onnx (both Apache 2.0, unpacked in Saved/Voices/program and Saved/Voices/model), then trims, pitches and
// levels each line into Saved/Voices/lines/<line id>.wav. Import them into the project with -run=TNWKImportVoices.
'use strict';
const fs = require('fs');
const path = require('path');
const { spawn } = require('child_process');

const root = path.join(__dirname, '..');
const voices = path.join(root, 'Saved', 'Voices');
const out = path.join(voices, 'lines');
const args = process.argv.slice(2);
const only = (args.includes('--only') ? args[args.indexOf('--only') + 1] : 'p01,p02,c1_01').split(',');
const force = args.includes('--force');
const cast = JSON.parse(fs.readFileSync(path.join(__dirname, 'voice-cast.json'), 'utf8'));
const lines = Object.values(JSON.parse(fs.readFileSync(path.join(root, 'Saved', 'Dialogue', 'lines.json'), 'utf8')).lines)
  .filter((line) => only.some((prefix) => line.id.startsWith(prefix + '_')));

const model = path.join(voices, 'model', 'kokoro-multi-lang-v1_0');
const program = fs.readdirSync(path.join(voices, 'program')).map((name) => path.join(voices, 'program', name, 'bin', 'sherpa-onnx-offline-tts.exe')).find((file) => fs.existsSync(file));
if (!program || !fs.existsSync(path.join(model, 'model.onnx'))) { console.error('The voice program or model is missing from Saved/Voices.'); process.exit(1); }
// Names and contractions the model's dictionary lacks, in its own sound symbols.
const extra = path.join(out, 'names.txt');
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(extra, Object.entries(cast.dictionary || {}).map(([word, sounds]) => `${word} ${sounds}\n`).join(''));
const known = new Set([...Object.keys(cast.dictionary || {}), ...fs.readFileSync(path.join(model, 'lexicon-us-en.txt'), 'utf8').split('\n').map((line) => line.split(/\s/)[0].toLowerCase())]);

function spoken(line) {
  let text = (cast.lines || {})[line.id] || line.subtitle;
  text = text.replace(/[*"“”]/g, '').replace(/[‘’]/g, "'");
  for (const [word, say] of Object.entries(cast.say || {})) { text = text.replace(new RegExp(`\\b${word.replace(/\./g, '\\.')}(?!\\w)`, 'g'), say); }
  return text;
}

function readWav(file) {
  const data = fs.readFileSync(file);
  let at = 12, rate = 24000;
  while (at < data.length) {
    const id = data.toString('ascii', at, at + 4), size = data.readUInt32LE(at + 4);
    if (id === 'fmt ') { rate = data.readUInt32LE(at + 12); if (data.readUInt16LE(at + 10) !== 1 || data.readUInt16LE(at + 22) !== 16) { throw new Error('expected 16-bit mono'); } }
    if (id === 'data') { const n = size >> 1, s = new Float32Array(n); for (let i = 0; i < n; i++) { s[i] = data.readInt16LE(at + 8 + i * 2) / 32768; } return { rate, s }; }
    at += 8 + size + (size & 1);
  }
  throw new Error('no data in ' + file);
}

function writeWav(file, rate, s) {
  const data = Buffer.alloc(44 + s.length * 2);
  data.write('RIFF', 0); data.writeUInt32LE(36 + s.length * 2, 4); data.write('WAVEfmt ', 8); data.writeUInt32LE(16, 16);
  data.writeUInt16LE(1, 20); data.writeUInt16LE(1, 22); data.writeUInt32LE(rate, 24); data.writeUInt32LE(rate * 2, 28); data.writeUInt16LE(2, 32); data.writeUInt16LE(16, 34);
  data.write('data', 36); data.writeUInt32LE(s.length * 2, 40);
  for (let i = 0; i < s.length; i++) { data.writeInt16LE(Math.round(Math.max(-1, Math.min(1, s[i])) * 32767), 44 + i * 2); }
  fs.writeFileSync(file, data);
}

/** Lower or higher by resampling (the generator is asked for the opposite speed, so the pace stays as cast), trimmed and levelled. */
function finish({ rate, s }, pitch) {
  const n = Math.floor((s.length - 1) / pitch);
  let r = new Float32Array(n);
  for (let i = 0; i < n; i++) { const x = i * pitch, k = Math.floor(x), f = x - k; r[i] = s[k] * (1 - f) + (s[k + 1] || 0) * f; }
  let a = 0, b = r.length - 1;
  while (a < b && Math.abs(r[a]) < 0.012) { a++; }
  while (b > a && Math.abs(r[b]) < 0.008) { b--; }
  r = r.slice(Math.max(0, a - Math.round(rate * 0.04)), Math.min(r.length, b + Math.round(rate * 0.12)));
  let sum = 0, count = 0;
  for (const v of r) { if (Math.abs(v) > 0.01) { sum += v * v; count++; } }
  const gain = 0.11 / Math.sqrt(sum / Math.max(1, count));
  const fade = Math.round(rate * 0.012);
  for (let i = 0; i < r.length; i++) {
    const v = r[i] * gain, m = Math.abs(v);
    r[i] = (m > 0.6 ? Math.sign(v) * (0.6 + 0.3 * Math.tanh((m - 0.6) / 0.3)) : v) * Math.min(1, i / fade, (r.length - 1 - i) / fade);
  }
  return r;
}

function make(line) {
  const who = cast.speakers[line.speaker];
  if (!who) { return Promise.reject(new Error(`${line.id}: no voice cast for ${line.speaker}`)); }
  const target = path.join(out, line.id + '.wav');
  if (!force && fs.existsSync(target)) { return Promise.resolve(null); }
  const raw = path.join(out, line.id + '.raw.wav');
  const speed = (((cast.speeds || {})[line.id] || who.speed) * (cast.pace || 1) / who.pitch).toFixed(3);
  return new Promise((resolve, reject) => {
    const run = spawn(program, [`--kokoro-model=${path.join(model, 'model.onnx')}`, `--kokoro-voices=${path.join(model, 'voices.bin')}`, `--kokoro-tokens=${path.join(model, 'tokens.txt')}`,
      `--kokoro-lexicon=${path.join(model, 'lexicon-us-en.txt')},${extra}`, '--num-threads=4', `--sid=${who.sid}`, `--speed=${speed}`, `--output-filename=${raw}`, spoken(line)], { stdio: ['ignore', 'pipe', 'pipe'] });
    let log = '';
    run.stdout.on('data', (d) => { log += d; }); run.stderr.on('data', (d) => { log += d; });
    run.on('error', reject);
    run.on('close', (code) => {
      if (code !== 0 || !fs.existsSync(raw)) { return reject(new Error(`${line.id}: ${log.slice(-400)}`)); }
      const wav = readWav(raw), s = finish(wav, who.pitch);
      fs.unlinkSync(raw);
      writeWav(target, wav.rate, s);
      resolve({ id: line.id, seconds: s.length / wav.rate, words: line.subtitle.split(/\s+/).length });
    });
  });
}

(async () => {
  fs.mkdirSync(out, { recursive: true });
  const missing = {};
  for (const line of lines) { for (const word of spoken(line).toLowerCase().match(/[a-z][a-z']*/g) || []) { if (!known.has(word)) { (missing[word] = missing[word] || []).push(line.id); } } }
  if (Object.keys(missing).length) { console.log('Not in the voice dictionary (give each a entry under "dictionary"):', missing); }
  if (args.includes('--check')) { return; }
  const queue = lines.slice(), done = [], failed = [];
  await Promise.all([0, 1, 2].map(async () => { while (queue.length) { const line = queue.shift(); try { const made = await make(line); if (made) { done.push(made); } } catch (error) { failed.push(error.message); } } }));
  for (const one of done.sort((x, y) => (x.words / x.seconds) - (y.words / y.seconds))) { console.log(one.id.padEnd(26), one.seconds.toFixed(2) + ' s', (one.words / one.seconds).toFixed(1) + ' words/s'); }
  console.log(`${done.length} made, ${lines.length - done.length - failed.length} kept, ${failed.length} failed`);
  if (failed.length) { console.error(failed.join('\n')); process.exit(1); }
})();
