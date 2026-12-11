'use strict';
// Builds world-state/fixtures/layers-golden.json: the golden span-layer table for US-WLD-02, the oracle the C++
// World State Director (FWorldStateResolver) must match from day one.
// Sources: the span-layer catalogue in docs/WORLD_STREAMING_ARCHITECTURE.md §2, the required-mission order in
// world-state/data/missions.json, flag values from world-state/data/outcomes.json (and the mission choices the
// reference build indexes with them), and world-state/data/objects.json (`mercy.layer`) for the parity check.
// Predicates are evaluated with the reference build's own evaluator (world-state/src/rules.js evalCond); there is
// no second evaluator here. Parity runs every campaign profile in world-state/test/helpers.js.
// Node.js only, no packages, no arguments; runs from any folder. Exits 1 and writes nothing on any failure.
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const root = path.resolve(__dirname, '..');
const rel = p => path.relative(root, p).split(path.sep).join('/');
const problems = [];
const fail = () => {
  console.error('layer-golden: ' + problems.length + ' failure(s):\n  ' + problems.join('\n  ') + '\nnothing written.');
  process.exit(1);
};

let loadContent, R, project, runCampaign, PROFILES;
try {
  ({ loadContent } = require(path.join(root, 'world-state/src/content.js')));
  R = require(path.join(root, 'world-state/src/rules.js'));
  ({ project } = require(path.join(root, 'world-state/src/project.js')));
  ({ runCampaign, PROFILES } = require(path.join(root, 'world-state/test/helpers.js')));
} catch (e) { problems.push(`cannot load the reference build: ${e.message}`); fail(); }

const read = p => fs.readFileSync(path.join(root, p), 'utf8');
const sha = s => crypto.createHash('sha256').update(s).digest('hex');

// ---------- content, through the reference build ----------
let c;
try {
  const r = loadContent();
  if (r.errors.length) problems.push(...r.errors.map(e => `world-state content: ${e}`));
  c = r.content;
} catch (e) { problems.push(`world-state content does not load: ${e.message}`); }
if (!c) fail();

const required = c.missionList.filter(m => m.required);
const index = new Map(required.map((m, i) => [m.id, i]));
const N = required.length;
const END = 2 * N;
const label = p => (p === END ? 'END' : required[p >> 1].id + (p & 1 ? '+' : ''));

// ---------- beat positions: M = 2i while running, M+ = 2i + 1 once complete, END = 2N ----------
const pos = (s, where) => {
  s = s.trim();
  if (s === 'END') return END;
  const done = s.endsWith('+');
  const id = done ? s.slice(0, -1) : s;
  if (!index.has(id)) { problems.push(`${where}: bound ${s} is not a required mission`); return NaN; }
  return 2 * index.get(id) + (done ? 1 : 0);
};

// ---------- span-layer catalogue (§2, "Layer catalogue" table only) ----------
const archPath = 'docs/WORLD_STREAMING_ARCHITECTURE.md';
const arch = read(archPath);
const start = arch.indexOf('#### Layer catalogue');
if (start < 0) { problems.push(`${archPath}: no "#### Layer catalogue" heading in §2`); fail(); }
const section = arch.slice(start).split('\n').slice(1);
const tableLines = [];
for (const l of section) { if (/^#/.test(l)) break; if (/^\|/.test(l)) tableLines.push(l); else if (tableLines.length) break; }
const cells = l => l.split('|').slice(1, -1).map(x => x.trim());

// Predicate text to a world-state condition: `<flag> = <value>` or `<flag> ≠ <value>` (also `!=`), joined by "and".
// `≠ v` becomes { not: { flag, eq: v } }, the form US-WLD-02 names (fact, flag with eq, mission with is, all, any, not).
const predFlags = new Set();
const translate = (text, where) => {
  if (!text) return null;
  const parts = text.split(/\s+and\s+/).map(t => t.trim());
  const conds = [];
  for (const t of parts) {
    const m = t.match(/^([a-z0-9_]+\.[a-z0-9_]+)\s*(=|≠|!=)\s*([A-Za-z0-9_]+)$/);
    if (!m) { problems.push(`${where}: cannot read predicate "${t}" (expected "flag = value" or "flag ≠ value")`); continue; }
    const [, flag, op, valText] = m;
    const def = c.flags.get(flag);
    if (!def) { problems.push(`${where}: predicate reads unknown flag '${flag}'`); continue; }
    if (def.multi) { problems.push(`${where}: '${flag}' is a multi-choice flag, which a layer predicate cannot read (make it a state variant)`); continue; }
    const value = def.options.find(o => String(o) === valText);
    if (value === undefined) { problems.push(`${where}: flag '${flag}' can never be ${valText} (options: ${def.options.join(', ')})`); continue; }
    predFlags.add(flag);
    conds.push(op === '=' ? { flag, eq: value } : { not: { flag, eq: value } });
  }
  return conds.length === 1 ? conds[0] : { all: conds };
};

const layers = [];
for (const l of tableLines) {
  const x = cells(l);
  if (x.length !== 5 || !/^`L_/.test(x[0])) continue;
  const name = x[0].replace(/`/g, '');
  const where = `catalogue row ${name}`;
  if (!/^L_[A-Za-z0-9]+_[A-Za-z0-9_]+$/.test(name)) problems.push(`${where}: name does not follow L_<Area>_<State>`);
  if (layers.some(L => L.name === name)) problems.push(`${where}: duplicate layer name`);
  const span = x[2].match(/^\[(.+),\s*(.+)\)$/);
  if (!span) { problems.push(`${where}: span "${x[2]}" is not [from, to)`); continue; }
  const L = { name, group: x[1].replace(/`/g, ''), fromS: span[1].trim(), toS: span[2].trim(), predText: x[3].replace(/`/g, '').trim() };
  L.from = pos(L.fromS, where); L.to = pos(L.toS, where);
  if (!(L.from < L.to)) problems.push(`${where}: span [${L.fromS}, ${L.toS}) is empty`);
  if (!L.group) problems.push(`${where}: no exclusivity group`);
  L.pred = translate(L.predText, where);
  layers.push(L);
}
if (!layers.length) problems.push(`${archPath}: no span layers found in the §2 catalogue`);
if (problems.length) fail();
layers.sort((a, b) => a.from - b.from || (a.name < b.name ? -1 : 1));
const groups = [...new Set(layers.map(L => L.group))].sort();

// ---------- synthetic story state at a position, evaluated only by the reference evaluator ----------
const stateAt = (p, flags) => {
  const s = project(c, []);
  for (let i = 0; i < N && 2 * i <= p; i++) {
    if (2 * i + 1 <= p) s.missions.set(required[i].id, 'complete');
    else { s.missions.set(required[i].id, 'active'); s.active = required[i].id; }
  }
  for (const [f, v] of Object.entries(flags)) if (v !== null) s.flags.set(f, v);
  return s;
};
const resolve = (p, s) => {
  const out = {};
  for (const g of groups) out[g] = [];
  for (const L of layers) if (L.from <= p && p < L.to && (!L.pred || R.evalCond(c, s, L.pred))) out[L.group].push(L.name);
  return out;
};

// Which flag values a real campaign can hold at a position (null means unset).
const flagReach = flag => {
  const def = c.flags.get(flag);
  const i = index.get(def.source);
  if (i === undefined) return { setFrom: 0, unsetUntil: END }; // set outside the required line: any position, either way
  const onStart = def.kind === 'promise' || (def.kind === 'freeze' && c.freezes.find(f => f.flag === flag).at.on === 'start');
  // Start freezes and promises are set before the mission's first stage; choices and completion freezes may still be unset while it runs.
  return onStart ? { setFrom: 2 * i, unsetUntil: 2 * i - 1 } : { setFrom: def.kind === 'freeze' ? 2 * i + 1 : 2 * i, unsetUntil: 2 * i };
};
const flagList = [...predFlags].sort();
const reach = new Map(flagList.map(f => [f, flagReach(f)]));
const valuesOf = f => [...c.flags.get(f).options].sort((a, b) => (String(a) < String(b) ? -1 : String(a) > String(b) ? 1 : 0)).concat([null]);
let combos = [{}];
for (const f of flagList) combos = combos.flatMap(k => valuesOf(f).map(v => ({ ...k, [f]: v })));

// ---------- the table, with exclusivity asserted on every row ----------
const rows = [];
const overlaps = new Map(); // group|names -> positions
for (let p = 0; p < END; p++) {
  for (const flags of combos) {
    const active = resolve(p, stateAt(p, flags));
    const reachable = flagList.every(f => { const r = reach.get(f); return flags[f] === null ? p <= r.unsetUntil : p >= r.setFrom; });
    for (const g of groups) {
      if (active[g].length > 1) {
        const key = `${g}: ${active[g].join(' + ')}`;
        if (!overlaps.has(key)) overlaps.set(key, []);
        overlaps.get(key).push(`${label(p)}${flagList.length ? ` (${flagList.map(f => `${f}=${flags[f] === null ? 'unset' : flags[f]}`).join(', ')})` : ''}`);
      }
    }
    const byGroup = {};
    for (const g of groups) byGroup[g] = active[g].length ? active[g].join(' + ') : null;
    rows.push({ position: label(p), index: p, flags, reachable, active: byGroup });
  }
}
for (const [k, ps] of overlaps) problems.push(`exclusivity: ${k} both active at ${ps.join('; ')}`);

// ---------- parity with mercy.layer over the reference build's campaigns ----------
const mercy = c.objects.get('mercy.layer');
if (!mercy) problems.push('objects.json has no mercy.layer object');
for (const o of c.objects.values()) {
  if (o.kind !== 'map_layer') continue;
  for (const v of o.variants) if (!layers.some(L => L.name === v.asset)) problems.push(`parity: ${o.id} variant '${v.id}' names '${v.asset}', which is not a catalogue row`);
}
const rowAt = (p, flags) => rows.find(r => r.index === p && flagList.every(f => r.flags[f] === flags[f]));
let checks = 0;
const parity = {};
if (mercy) {
  for (const name of Object.keys(PROFILES).sort()) {
    const prof = PROFILES[name];
    const seen = [];
    const check = w => {
      const s = w.state();
      const done = w.journal.filter(e => e.type === 'MissionCompleted' && index.has(e.data.mission));
      if (!done.length || s.active) return;
      const last = done[done.length - 1].data.mission;
      const p = 2 * index.get(last) + 1;
      // Compare the variant the current state selects, not w.resolve(): mercy.layer reveals on the next entry to
      // Mercy, while span layers are applied under the cover that ends the mission (WORLD_STREAMING_ARCHITECTURE.md
      // §2, change policy). The player always re-enters under that cover, so the two agree whenever Mercy is seen.
      const v = mercy.variants.find(x => !x.when || w.check(x.when));
      const live = layers.filter(L => L.from <= p && p < L.to && (!L.pred || w.check(L.pred))).map(L => L.name).sort();
      const flags = Object.fromEntries(flagList.map(f => [f, w.flag(f) === undefined ? null : w.flag(f)]));
      const row = rowAt(p, flags);
      const golden = row ? Object.values(row.active).filter(Boolean).flatMap(x => x.split(' + ')).sort() : null;
      checks++;
      seen.push(`${label(p)}:${v.asset}`);
      if (!live.includes(v.asset)) problems.push(`parity (${name}) at ${label(p)}: mercy.layer shows '${v.id}' (${v.asset}), not in the active set [${live.join(', ')}]`);
      if (!row) problems.push(`parity (${name}) at ${label(p)}: no golden row for ${JSON.stringify(flags)}`);
      else {
        if (golden.join() !== live.join()) problems.push(`parity (${name}) at ${label(p)}: golden row [${golden.join(', ')}] differs from the live resolve [${live.join(', ')}]`);
        if (!row.reachable) problems.push(`parity (${name}) at ${label(p)}: the campaign reached a row marked unreachable (${JSON.stringify(flags)})`);
      }
    };
    const before = {};
    for (const m of required) {
      const own = prof.before && prof.before[m.id];
      before[m.id] = w => { check(w); if (own) own(w); };
    }
    try {
      const w = runCampaign(c, { ...prof, before });
      check(w);
      if (seen.length !== N) problems.push(`parity (${name}): checked ${seen.length} completed-mission positions, expected ${N}`);
      parity[name] = Object.fromEntries(flagList.map(f => [f, w.flag(f) === undefined ? null : w.flag(f)]));
    } catch (e) { problems.push(`parity (${name}): campaign failed in the reference build: ${e.message}`); }
  }
}

if (problems.length) fail();

// ---------- write: header pretty, one row per line, so diffs show exactly which rows moved ----------
const catalogueText = tableLines.join('\n');
const header = {
  description: 'Golden span-layer table for US-WLD-02 (TNWK.World.Resolver.Golden). Generated by node tools/layer-golden.js; do not edit by hand.',
  notice: 'The Names We Keep: unofficial fan concept. Not affiliated with or endorsed by Rockstar Games.',
  contentVersion: c.version,
  sources: {
    [`${archPath} (§2 layer catalogue table)`]: sha(catalogueText),
    'world-state/data/missions.json': sha(read('world-state/data/missions.json')),
    'world-state/data/outcomes.json': sha(read('world-state/data/outcomes.json')),
    'world-state/data/objects.json': sha(read('world-state/data/objects.json')),
    'world-state/src/rules.js': sha(read('world-state/src/rules.js'))
  },
  positions: { rule: 'required mission index i: M = 2i while it runs, M+ = 2i + 1 once complete; END = 2N', count: END, END },
  legend: 'Each row: position label and number, the value of every flag a layer predicate reads (null = unset), whether a real campaign can hold those values there, and the active span layer in each exclusivity group (null = none). A span [from, to) contains position p when from <= p < to.',
  groups,
  flags: flagList.map(f => ({ flag: f, values: valuesOf(f), setFrom: label(reach.get(f).setFrom), unsetThrough: reach.get(f).unsetUntil < 0 ? null : label(reach.get(f).unsetUntil) })),
  catalogue: layers.map(L => ({ name: L.name, group: L.group, from: L.fromS, to: L.toS, fromIndex: L.from, toIndex: L.to, predicateText: L.predText || null, predicate: L.pred })),
  parity: { checks, profiles: parity }
};
const body = JSON.stringify(header, null, 2).replace(/\n}$/, '');
const out = `${body},\n  "rows": [\n${rows.map(r => '    ' + JSON.stringify(r)).join(',\n')}\n  ]\n}\n`;
JSON.parse(out); // guards the hand-built layout
const target = path.join(root, 'world-state/fixtures/layers-golden.json');
fs.mkdirSync(path.dirname(target), { recursive: true });
fs.writeFileSync(target, out);
console.log(`layer-golden: content ${c.version}, ${layers.length} span layers in ${groups.length} groups, ${END} positions × ${combos.length} flag combinations = ${rows.length} rows (${rows.filter(r => r.reachable).length} reachable); exclusivity ok; parity ok on ${checks} M+ positions across ${Object.keys(parity).length} profiles. Wrote ${rel(target)}.`);
