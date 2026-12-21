'use strict';
// The Unreal Development/Test snapshot fixture. All answers are projected by the Node reference.
const fs = require('node:fs');
const path = require('node:path');
const { createHash } = require('node:crypto');
const { ROOT, FILES } = require('../src/content');
const { VALUE_NAMES, expand } = require('../src/rules');
const { content, runCampaign, PROFILES } = require('../test/helpers');

const OUTPUT = path.join(ROOT, 'exports', 'beat-snapshots.json');
const YARD_FIXTURE = 'qa.c4_04.low_fund';

function snapshot(w) {
  const c = w.c;
  const s = w.state();
  const availableMissions = w.available();
  const facts = w.facts();
  const knowers = expand(c, [...c.facts.values()].flatMap(fact => [...(fact.knownAtStart || []), ...(fact.knownBy || [])]));
  for (const mission of c.missionList) {
    for (const reveal of mission.reveals || []) for (const person of expand(c, reveal.to)) knowers.add(person);
  }
  const bands = Object.fromEntries([...c.tracks].map(([id, t]) => [id, t.scope === 'person'
    ? Object.fromEntries(t.people.map(person => [person, w.band(id, person)]))
    : w.band(id)]));
  bands.fund = w.band('fund');
  const expiringArcs = {};
  for (const cutoff of new Set(c.arcs.map(arc => arc.expiresBefore))) {
    expiringArcs[cutoff] = w.expiringArcs(cutoff).map(arc => arc.id);
  }
  return {
    beat: w.beat(), date: s.date, chapter: w.chapter(), protagonist: w.protagonist(),
    facts: Object.fromEntries(facts), outcomes: Object.fromEntries(s.flags), bands,
    objects: Object.fromEntries([...c.objects.keys()].map(id => {
      const { id: variant, asset } = w.resolve(id);
      return [id, { variant, asset }];
    })),
    freeRoam: s.freeRoam, availableMissions,
    whyNotStart: Object.fromEntries(c.missionList.filter(m => !availableMissions.includes(m.id))
      .map(m => [m.id, w.whyNotStart(m.id)])),
    expiringArcs,
    values: Object.fromEntries(VALUE_NAMES.map(name => [name, w.value(name)])),
    pendingAcks: w.pendingAcks(),
    knows: Object.fromEntries([...knowers].map(person =>
      [person, [...facts.keys()].filter(id => w.knows(person, id))]).filter(([, ids]) => ids.length))
  };
}

function recordCampaign(c, options, stopAt) {
  const snapshots = [];
  runCampaign(c, {
    ...options,
    stopAfter: stopAt,
    afterStart: (world, id) => { if (world.c.missions.get(id).required) snapshots.push(snapshot(world)); },
    after: world => snapshots.push(snapshot(world))
  });
  return snapshots;
}

function selectedSnapshot(c, options, mission, phase) {
  let result;
  const capture = (w, id) => { if (id === mission) result = snapshot(w); };
  runCampaign(c, { ...options, stopAfter: mission, [phase === 'Running' ? 'afterStart' : 'after']: capture });
  if (!result) throw new Error(`Missing ${mission} ${phase} snapshot`);
  return result;
}

function buildExport(c = content()) {
  const campaigns = Object.fromEntries(Object.entries(PROFILES).map(([profile, options]) =>
    [profile, recordCampaign(c, options)]));
  const overrides = [];
  for (const [id, mission, choices] of [
    ['c1_01.wage_packets', 'C1_01', ['kept', 'returned']],
    ['c1_02.wagon_lent', 'C1_02', [true, false]]
  ]) {
    for (const value of choices) {
      overrides.push({ id, value, snapshot: selectedSnapshot(c, {
        ...PROFILES.generous, choices: { ...PROFILES.generous.choices, [id]: value }
      }, mission, 'After') });
    }
  }
  const assault = w => w.recordConduct({ act: 'assault', victim: { class: 'worker' }, zone: 'rail_corridor',
    witnesses: ['bea'], identified: 'description' });
  for (const [value, options] of [
    ['few', PROFILES.generous],
    ['some', PROFILES.careless],
    ['many', { ...PROFILES.careless, during: { 'C4_03:workers': assault } }]
  ]) {
    const id = 'c4_03.injuries';
    overrides.push({ id, value, snapshot: selectedSnapshot(c, options, 'C4_04', 'Running') });
  }
  for (const entry of overrides) {
    if (entry.snapshot.outcomes[entry.id] !== entry.value) throw new Error(`Replay did not produce ${entry.id}=${entry.value}`);
  }
  const yard = selectedSnapshot(c, {
    ...PROFILES.careless,
    before: { ...PROFILES.careless.before, C4_04: w => w.addFund({
      kind: 'supplies', amount: -25, legitimate: false, source: 'qa_fixture'
    }) }
  }, 'C4_04', 'Running');
  return { formatVersion: 1, contentVersion: c.version, campaigns, overrides, fixtures: { [YARD_FIXTURE]: yard } };
}

function render(c) {
  const { campaigns, overrides, fixtures, ...header } = buildExport(c);
  header.sourceFiles = Object.fromEntries(Object.keys(FILES).sort().map(id => {
    const file = `data/${id}.json`;
    const text = fs.readFileSync(path.join(ROOT, file), 'utf8').replace(/^\uFEFF/, '').replace(/\r\n/g, '\n');
    return [file, createHash('sha1').update(text).digest('hex')];
  }));
  const rows = [];
  const row = (key, value) => rows.push(JSON.stringify(key) + ':' + JSON.stringify(value));
  for (const [profile, snapshots] of Object.entries(campaigns)) {
    for (const value of snapshots) row(`profile/${profile}/${value.beat.mission}/${value.beat.phase}`, value);
  }
  for (const entry of overrides) row(`outcome/${entry.id}/${entry.value}`, entry.snapshot);
  for (const [id, value] of Object.entries(fixtures)) row(`fixture/${id}`, value);
  // Independent JSON records on separate lines let the Unreal backend index offsets and parse only the selected snapshot.
  return JSON.stringify(header).slice(0, -1) + ',\n"snapshots":{\n' + rows.join(',\n') + '\n}\n}\n';
}

if (require.main === module) {
  const output = render();
  if (process.argv[2] === '--check') {
    if (!fs.existsSync(OUTPUT) || fs.readFileSync(OUTPUT, 'utf8').replace(/\r\n/g, '\n') !== output) {
      console.error('Stale beat snapshots. Run node world-state/tools/export-beats.js');
      process.exitCode = 1;
    }
  } else if (process.argv.length === 2) {
    fs.mkdirSync(path.dirname(OUTPUT), { recursive: true });
    fs.writeFileSync(OUTPUT, output);
    console.log(`Wrote ${path.relative(ROOT, OUTPUT)} (${Buffer.byteLength(output)} bytes)`);
  } else {
    console.error('Usage: node world-state/tools/export-beats.js [--check]');
    process.exitCode = 1;
  }
}

module.exports = { OUTPUT, YARD_FIXTURE, buildExport, render };
