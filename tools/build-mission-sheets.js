'use strict';
// Builds docs/MISSION_BUILD_SHEETS.md: one build sheet per mission, generated from the sources so it never drifts.
// Sources: world-state/data (missions, facts, outcomes, objects, arcs), the span-layer catalogue and mission locks in
// docs/WORLD_STREAMING_ARCHITECTURE.md §2 and §4, and the backlog story map and story files.
// Node.js only, no packages, no arguments; runs from any folder. Exits 1 without writing if a source cannot be read.
const fs = require('fs');
const path = require('path');

const root = path.resolve(__dirname, '..');
const read = p => fs.readFileSync(path.join(root, p), 'utf8');
const json = p => JSON.parse(read(p));
const { condText } = require(path.join(root, 'world-state/tools/cond-text.js'));

const missions = json('world-state/data/missions.json').missions;
const facts = json('world-state/data/facts.json').facts;
const freezes = json('world-state/data/outcomes.json').freezes;
const objects = json('world-state/data/objects.json').objects;
const arcs = json('world-state/data/arcs.json').arcs;
const arch = read('docs/WORLD_STREAMING_ARCHITECTURE.md');
const readme = read('docs/backlog/README.md');

const required = missions.filter(m => m.required);
const byId = new Map(missions.map(m => [m.id, m]));
const problems = [];

// ---------- beat positions: M = 2i while running, M+ = 2i + 1 once complete, END = 2N ----------
const index = new Map(required.map((m, i) => [m.id, i]));
const pos = s => {
  s = s.trim();
  if (s === 'END') return 2 * required.length;
  const done = s.endsWith('+');
  const id = done ? s.slice(0, -1) : s;
  if (!index.has(id)) { problems.push(`catalogue bound ${s} is not a required mission`); return NaN; }
  return 2 * index.get(id) + (done ? 1 : 0);
};

// ---------- span-layer catalogue (§2) ----------
const cells = l => l.split('|').slice(1, -1).map(c => c.trim());
const layers = [];
for (const l of arch.split('\n')) {
  const c = cells(l);
  if (c.length !== 5 || !/^`L_/.test(c[0])) continue;
  const span = c[2].match(/^\[(.+),\s*(.+)\)$/);
  if (!span) { problems.push(`layer ${c[0]} has no span`); continue; }
  layers.push({ name: c[0].replace(/`/g, ''), group: c[1], fromS: span[1].trim(), toS: span[2].trim(), from: pos(span[1]), to: pos(span[2]), pred: c[3].replace(/`/g, ''), contents: c[4] });
}
if (!layers.length) problems.push('no span layers found in WORLD_STREAMING_ARCHITECTURE.md §2');
const lname = L => L.pred ? `${L.name} (if ${L.pred})` : L.name;

// ---------- mission locks (§4) ----------
const locks = new Map();
const lockStart = arch.indexOf('#### Mission locks');
if (lockStart >= 0) {
  for (const l of arch.slice(lockStart).split('\n').slice(1)) {
    if (/^#/.test(l)) break;
    const c = cells(l);
    if (c.length === 4 && /^(P0\d|C\d_\d{2}|E0\d)/.test(c[0])) locks.set(c[0].split(' ')[0], `${c[1]}, ${c[2]}${c[3] ? `; ${c[3]}` : ''}`.replace(/`/g, ''));
  }
}
const FLASH = new Set(['P02', 'C4_03', 'C5_04']);

// ---------- backlog: story map and Missions fields ----------
const map = [];
for (const l of readme.split('\n')) { const c = cells(l); if (c.length === 7 && /^US-/.test(c[0])) map.push({ id: c[0], title: c[1], ms: c[4] }); }
const storyMissions = new Map();
const storiesDir = path.join(root, 'docs/backlog/stories');
for (const f of fs.readdirSync(storiesDir).filter(f => f.endsWith('.md'))) {
  for (const part of fs.readFileSync(path.join(storiesDir, f), 'utf8').split(/^(?=## US-)/m)) {
    const id = (part.match(/^## (US-[A-Z]+-\d{2}):/) || [])[1];
    const ms = (part.match(/^- \*\*Missions:\*\* (.*)$/m) || [])[1];
    if (id && ms) storyMissions.set(id, new Set(ms.match(/\b(?:P0\d|C\d_\d{2}|E0\d|A_[A-Z]+_\d)\b/g) || []));
  }
}
const production = new Map(); // mission -> story that scripts it
const order = required.map(m => m.id);
for (const s of map) {
  const r = s.title.match(/\b(P0\d|C\d_\d{2}|E0\d) to (P0\d|C\d_\d{2}|E0\d)\b/);
  if (r && s.ms === 'M5') for (let i = order.indexOf(r[1]); i >= 0 && i <= order.indexOf(r[2]); i++) production.set(order[i], `${s.id} (M5)`);
  if (/companion stories/i.test(s.title)) for (const m of missions.filter(x => !x.required)) production.set(m.id, `${s.id} (${s.ms})`);
}
for (const id of ['P01', 'P02', 'C1_01']) if (!production.has(id)) production.set(id, 'M2 first slice (backlog README, milestone M2)');
const named = id => map.filter(s => storyMissions.get(s.id) && storyMissions.get(s.id).has(id)).map(s => s.id);

// ---------- world-state links ----------
const factsBy = id => facts.filter(f => f.establishedBy === id);
const freezesAt = id => freezes.filter(f => f.at && f.at.mission === id);
const refs = (cond, keys) => { const s = JSON.stringify(cond || {}); return keys.some(k => s.includes(`"${k}"`)); };
const variantsFor = m => {
  const keys = [m.id, ...factsBy(m.id).map(f => f.id), ...freezesAt(m.id).map(f => f.flag)];
  const out = [];
  for (const o of objects) for (const v of o.variants) if (v.when && refs(v.when, keys)) out.push(`\`${o.id}\` → \`${v.id}\` when ${condText(v.when)}${o.reveal === 'nextEntry' ? ', shown on the next entry to the zone' : ''}`);
  return out;
};

// ---------- sheets ----------
const out = [];
const line = s => out.push(s);
const list = (label, xs) => line(`- **${label}:** ${xs.length ? xs.join('; ') : 'none'}`);
const gapsAll = [];

line('# Mission build sheets');
line('');
line('*The Names We Keep: unofficial fan concept. Not affiliated with or endorsed by Rockstar Games.*');
line('');
line('Built by `node tools/build-mission-sheets.js` from `world-state/data`, `docs/WORLD_STREAMING_ARCHITECTURE.md` (§2 span-layer catalogue, §4 mission locks) and `docs/backlog/`. Do not edit this file by hand: change a source and run the script again.');
line('');
line('**Purpose.** One sheet per mission, so whoever scripts it (US-GPL-09 to US-GPL-16 in M5, the first slice in M2) sees everything the systems must provide, and so the M4 exit criterion "all 36 required missions are buildable from the systems" can be checked mission by mission. The "Gaps" line on each sheet and the summary at the end are produced by checks, not by hand.');
line('');
line('**How to read a sheet.** Beat positions follow §2: `M` is the mission while it runs, `M+` once it is complete. "Layers while running" is every span layer whose span contains `M`; a layer with a predicate shows only when the predicate holds. "Changes at start" apply under the mission\'s start fade, "changes at end" under its end fade. Variants are the world-state objects whose conditions read this mission, a fact it establishes or a flag it freezes. Story facts never change with outcomes; only outcomes do.');
line('');
line('## Summary of the 36 required missions');
line('');
line('| Mission | Title | Plays as | Date window | Place | Free roam after | Lock | Scripted in |');
line('|---|---|---|---|---|---|---|---|');
for (const m of required) line(`| ${m.id} | ${m.title} | ${m.playable} | ${m.window.earliest} to ${m.window.latest} | ${m.location.place} | ${m.freeRoamAfter || 'open'} | ${locks.has(m.id) ? 'yes' : ''} | ${production.get(m.id) || '**none**'} |`);
line('');

let chapter = '';
for (const m of required) {
  if (m.chapter !== chapter) { chapter = m.chapter; line(`## Chapter ${chapter === 'P' ? 'P: prologue' : chapter === 'E' ? 'E: epilogue' : chapter.slice(1)}`); line(''); }
  const p = 2 * index.get(m.id);
  const running = layers.filter(L => L.from <= p && p < L.to).map(lname);
  const startOn = layers.filter(L => L.from === p).map(lname), startOff = layers.filter(L => L.to === p).map(lname);
  const endOn = layers.filter(L => L.from === p + 1).map(lname), endOff = layers.filter(L => L.to === p + 1).map(lname);
  const gaps = [];
  line(`### ${m.id}: ${m.title}`);
  line('');
  line(`- **Plays as:** ${m.playable}, with ${m.companions && m.companions.length ? m.companions.join(', ') : 'no companions'}. **Place:** ${m.location.place} (zone \`${m.location.zone}\`). **Window:** ${m.window.earliest} to ${m.window.latest}. **After:** ${m.prerequisites && m.prerequisites.length ? m.prerequisites.join(', ') : 'game start'}.`);
  if (m.relationshipBeat) line(`- **Beat:** ${m.relationshipBeat}`);
  line(`- **Stages:** ${m.stages.map(s => `\`${s.id}\` ${s.objective.toLowerCase()}${s.checkpoint ? ' (checkpoint)' : ''}`).join(' → ')}. **Failure:** ${m.failure && m.failure.conditions.length ? `${m.failure.conditions.join(', ')}; restart from \`${m.failure.restartFrom}\`` : 'none'}. **Free roam after:** ${m.freeRoamAfter || 'open'}.`);
  list('Establishes', factsBy(m.id).map(f => `\`${f.id}\` (${f.statement.replace(/\.$/, '')})`));
  list('Freezes', freezesAt(m.id).map(f => `\`${f.flag}\` at ${f.at.on}`));
  list('Layers while running', running);
  list('Changes at start', [...startOn.map(x => `+${x}`), ...startOff.map(x => `−${x}`)]);
  list('Changes at end', [...endOn.map(x => `+${x}`), ...endOff.map(x => `−${x}`)]);
  list('Variants', variantsFor(m));
  if (m.nextConsequence) line(`- **Next consequence:** ${(m.nextConsequence.objects || []).map(o => `\`${o}\``).join(', ')}${m.nextConsequence.note ? `. ${m.nextConsequence.note}` : ''}`);
  line(`- **Look:** ${locks.has(m.id) ? `locked: ${locks.get(m.id)}` : 'free-roam clock and weather inside the date window'}${FLASH.has(m.id) ? '. Photosensitivity: tested in SDR and HDR under the Flash Governor (US-REN-06, US-QA-03)' : ''}.`);
  line(`- **Scripted in:** ${production.get(m.id) || 'none'}. **Stories that name it:** ${named(m.id).join(', ') || 'none'}.`);
  // checks
  if (!production.has(m.id)) gaps.push('no story scripts this mission');
  for (const o of (m.nextConsequence && m.nextConsequence.objects) || []) if (!objects.some(x => x.id === o)) gaps.push(`next-consequence object \`${o}\` is not in objects.json`);
  if (m.failure && m.failure.restartFrom && m.failure.restartFrom !== 'missionStart' && !m.stages.some(s => s.id === m.failure.restartFrom)) gaps.push(`failure restarts from unknown stage \`${m.failure.restartFrom}\``);
  if (m.failure && m.failure.conditions.length && !m.stages.some(s => s.checkpoint) && m.failure.restartFrom !== 'missionStart') gaps.push('failure can restart mid-mission but no stage is a checkpoint');
  if (FLASH.has(m.id) && !named(m.id).includes('US-REN-06') && !named(m.id).includes('US-QA-03')) gaps.push('photosensitivity test mission not named by US-REN-06 or US-QA-03');
  if (!named(m.id).length) gaps.push('no story names this mission in its Missions field');
  line(`- **Gaps:** ${gaps.length ? gaps.join('; ') : 'none found by the checks'}.`);
  line('');
  for (const g of gaps) gapsAll.push(`${m.id}: ${g}`);
}

line('## Companion stories');
line('');
line('Eight optional arcs from `world-state/data/arcs.json`. They deepen the campaign but never carry a required fact, and none gates the ending.');
line('');
for (const a of arcs) {
  const ms = a.missions.map(id => byId.get(id)).filter(Boolean);
  line(`### ${a.title} (\`${a.id}\`)`);
  line('');
  line(`- **Missions:** ${ms.map(m => `\`${m.id}\` ${m.title}, as ${m.playable}, ${m.location.place}, ${m.window.earliest} to ${m.window.latest}, after ${(m.prerequisites || []).join(', ') || 'game start'}`).join('; ')}.`);
  line(`- **Expires before:** ${a.expiresBefore || 'never'}. **Payoff:** ${a.payoff || 'none stated'}.`);
  const gaps = [];
  for (const id of a.missions) { if (!byId.has(id)) gaps.push(`mission \`${id}\` is not in missions.json`); else if (!production.has(id)) gaps.push(`no story scripts \`${id}\``); }
  line(`- **Scripted in:** ${production.get(a.missions[0]) || 'none'}. **Gaps:** ${gaps.length ? gaps.join('; ') : 'none found by the checks'}.`);
  line('');
  for (const g of gaps) gapsAll.push(`${a.id}: ${g}`);
}

line('## Gaps found by the checks');
line('');
if (gapsAll.length) for (const g of gapsAll) line(`- ${g}`); else line('- None.');
line('');
line('Decisions and dependency changes raised while the M5 stories were written are recorded in `AGENTS.md`, under "From the backlog drafting".');

if (problems.length) { console.error('build-mission-sheets: ' + problems.join('\n  ') + '\nnothing written.'); process.exit(1); }
const target = path.join(root, 'docs/MISSION_BUILD_SHEETS.md');
fs.writeFileSync(target, out.join('\n') + '\n');
console.log(`build-mission-sheets: ${required.length} required missions, ${arcs.length} arcs, ${layers.length} span layers, ${locks.size} locks; ${gapsAll.length} gap(s). Wrote ${path.relative(root, target)}.`);
