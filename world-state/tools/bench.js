'use strict';
// Times the operations that run on the player's machine: replaying a whole campaign's journal,
// resolving every world object on arrival, and loading a save. Prints medians of several runs.
// Usage: node tools/bench.js
const os = require('os');
const { loadContent } = require('../src/content');
const { World } = require('../src/world');
const { makeSave, loadSave } = require('../src/save');
const { runCampaign, PROFILES } = require('../test/helpers');

const { content: c, errors } = loadContent();
if (errors.length) { console.error(errors.join('\n')); process.exit(1); }

const median = xs => xs.sort((a, b) => a - b)[Math.floor(xs.length / 2)];
const time = (fn, runs = 21) => median(Array.from({ length: runs }, () => { const t = process.hrtime.bigint(); fn(); return Number(process.hrtime.bigint() - t) / 1e6; }));

const w = runCampaign(c, PROFILES.generous);
const journal = w.journal;
const text = JSON.stringify(makeSave(w, { savedAt: '2026-12-09T00:00:00.000Z' }));

const replay = time(() => new World(c, journal).state());
const resolveAll = time(() => { const x = new World(c, journal); for (const id of c.objects.keys()) x.resolve(id); });
const load = time(() => loadSave(c, text));

console.log(`Machine: ${os.cpus()[0].model.trim()}, ${os.cpus().length} threads, Node ${process.version}`);
console.log(`Full generous campaign: ${journal.length} journal events, save file ${Math.round(text.length / 1024)} KB`);
console.log(`Replay whole journal: ${replay.toFixed(2)} ms`);
console.log(`Resolve all ${c.objects.size} world objects on arrival: ${resolveAll.toFixed(2)} ms`);
console.log(`Load, verify and replay the save: ${load.toFixed(2)} ms`);
