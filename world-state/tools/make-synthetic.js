'use strict';
// Writes a synthetic world-state content set N times today's size (default 10) for the capacity tests in US-TLS-01
// (criterion 7) and US-WLD-02. Deterministic: the same input always gives the same output.
//
// The 36 required missions stay as they are, because they are the campaign spine and the mission ID pattern admits
// only the bible's IDs. Everything else is scaled from templates: companion arcs are cloned with letters-only IDs
// (A_SYNAB_1, never colliding with a real arc), world objects are cloned with a `.synN` suffix, and descriptive
// text on the clones is lengthened for the 10x text-data headroom. The output is a complete content root
// (data/ and schema/) that the reference loader validates exactly like the real content.
//
// Usage: node world-state/tools/make-synthetic.js [--scale N]   Output: Saved/Synthetic/ at the repository root.
const fs = require('fs');
const path = require('path');
const { readRaw, loadContent, ROOT } = require('../src/content');

const arg = process.argv.indexOf('--scale');
const SCALE = arg > 0 ? Number(process.argv[arg + 1]) : 10;
if (!Number.isInteger(SCALE) || SCALE < 1 || SCALE > 50) { console.error('make-synthetic: --scale must be an integer from 1 to 50'); process.exit(1); }

const repo = path.join(ROOT, '..');
const outRoot = path.join(repo, 'Saved', 'Synthetic');
const t0 = process.hrtime.bigint();
const raw = readRaw();
const clone = x => JSON.parse(JSON.stringify(x));

// Letters-only tags: SYNAA, SYNAB, ... (the mission ID pattern is A_[A-Z]+_[1-2]).
const tag = i => 'SYN' + String.fromCharCode(65 + Math.floor(i / 26) % 26) + String.fromCharCode(65 + (i % 26)) + (i >= 676 ? String.fromCharCode(65 + Math.floor(i / 676)) : '');
const longer = (s, n) => (s ? Array.from({ length: n }, () => s).join(' ') : s);

// ---------- companion arcs ----------
const missions = raw.missions.missions;
const required = missions.filter(m => m.required);
const optional = missions.filter(m => !m.required);
const templates = raw.arcs.arcs;
const targetMissions = missions.length * SCALE;
const arcsNeeded = Math.max(0, Math.floor((targetMissions - missions.length) / 2));
const newMissions = [];
const newArcs = [];
for (let i = 0; i < arcsNeeded; i++) {
  const tpl = templates[i % templates.length];
  const t = tag(i);
  const idMap = new Map(tpl.missions.map((id, k) => [id, `A_${t}_${k + 1}`]));
  for (const oldId of tpl.missions) {
    const m = clone(optional.find(x => x.id === oldId));
    const oldPrefix = oldId.toLowerCase();
    m.id = idMap.get(oldId);
    m.title = `${m.title} (synthetic ${t})`;
    m.prerequisites = m.prerequisites.map(p => idMap.get(p) || p);
    const text = JSON.stringify(m).split(`"${oldPrefix}.`).join(`"${m.id.toLowerCase()}.`);
    const out = JSON.parse(text);
    if (out.relationshipBeat) out.relationshipBeat = longer(out.relationshipBeat, SCALE);
    if (out.nextConsequence && out.nextConsequence.note) out.nextConsequence.note = longer(out.nextConsequence.note, SCALE);
    newMissions.push(out);
  }
  newArcs.push({ ...clone(tpl), id: `arc.syn_${t.slice(3).toLowerCase()}`, title: `${tpl.title} (synthetic ${t})`, missions: tpl.missions.map(id => idMap.get(id)) });
}
raw.missions.missions = [...missions, ...newMissions];
raw.arcs.arcs = [...templates, ...newArcs];

// ---------- world objects ----------
const objects = raw.objects.objects;
const newObjects = [];
for (let k = 1; k < SCALE; k++) {
  for (const o of objects) {
    const c = clone(o);
    c.id = `${o.id}.syn${k}`;
    c.description = longer(c.description, SCALE);
    newObjects.push(c);
  }
}
raw.objects.objects = [...objects, ...newObjects];
// contentVersion stays as it is: the schema admits only MAJOR.MINOR.PATCH, and the output folder marks the set as synthetic.

// ---------- write a complete content root ----------
fs.rmSync(outRoot, { recursive: true, force: true });
fs.mkdirSync(path.join(outRoot, 'data'), { recursive: true });
fs.mkdirSync(path.join(outRoot, 'schema'), { recursive: true });
for (const [k, v] of Object.entries(raw)) fs.writeFileSync(path.join(outRoot, 'data', `${k}.json`), JSON.stringify(v, null, 2) + '\n');
for (const f of fs.readdirSync(path.join(ROOT, 'schema'))) fs.copyFileSync(path.join(ROOT, 'schema', f), path.join(outRoot, 'schema', f));
const tWrite = process.hrtime.bigint();

// ---------- validate with the reference loader ----------
const { content, errors } = loadContent(outRoot);
const tLoad = process.hrtime.bigint();
const ms = (a, b) => (Number(b - a) / 1e6).toFixed(0);
if (errors.length) {
  console.error(`make-synthetic: the x${SCALE} set does not validate (${errors.length} error(s)):\n  ` + errors.slice(0, 20).join('\n  '));
  process.exit(1);
}
const variants = [...content.objects.values()].reduce((n, o) => n + o.variants.length, 0);
const bytes = fs.readdirSync(path.join(outRoot, 'data')).reduce((n, f) => n + fs.statSync(path.join(outRoot, 'data', f)).size, 0);
console.log(`make-synthetic: x${SCALE} content ${content.version}: ${content.missionList.length} missions (${required.length} required), ${content.arcs.length} arcs, ${content.objects.size} objects with ${variants} variants, ${(bytes / 1048576).toFixed(1)} MB. Generated in ${ms(t0, tWrite)} ms, validated in ${ms(tWrite, tLoad)} ms. Wrote ${path.relative(repo, outRoot)}.`);
