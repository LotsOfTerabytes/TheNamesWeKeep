'use strict';
// Writes Source/TNWKStory/Private/Conduct/Tests/conduct-golden.json: the Node conduct rules' answers, checked by
// the C++ automation tests TNWK.Conduct.* (US-NAR-05). Node built-ins only; run from any folder:
//   node world-state/tools/make-conduct-fixture.js
// Regenerate after any rule or content change.
//
// "groups" is exhaustive over act x victim class x identification x jurisdiction x every set of witnesses: one
// FNV-1a hash per group, folded over every witness set in bit order, so the file stays small and a mismatch still
// names its act, class, identification and zone. "zones" pins the warrant for one act in every zone.
// "scenarios" are scripted calls with the full answer after each one: what the call returned, what is owed, which
// scenes the next arrival or mission start would play, and what the act changed.

const fs = require('fs');
const path = require('path');
const { loadContent } = require('../src/content');
const { World, WorldError } = require('../src/world');
const { assess } = require('../src/conduct');
const { runCampaign, playOne } = require('../test/helpers');

const { content: c, errors } = loadContent();
if (errors.length) { console.error(errors.join('\n')); process.exit(1); }

const PEOPLE = c.tracks.get('trust').people;
const WITNESSES = [...PEOPLE, 'coach_guard'];
const IDENTIFIED = ['none', 'description', 'named'];

// ---- exhaustive assessment ----

const fold = (h, v) => Math.imul((h ^ v) >>> 0, 16777619) >>> 0;

function foldAssessment(h, a) {
  h = fold(h, a.protected ? 1 : 0);
  h = fold(h, a.severity || 0);
  h = fold(h, a.warrant ? 1 : 0);
  h = fold(h, a.harm);
  h = fold(h, a.needsAck ? 1 : 0);
  h = fold(h, a.unknown ? 1 : 0);
  for (const p of PEOPLE) { h = fold(h, p in a.trust ? 1 : 0); h = fold(h, a.trust[p] || 0); }
  return h;
}

const zones = [...c.zones.values()];
const groupZones = [...new Set(zones.map(z => z.jurisdiction))].map(j => zones.find(z => z.jurisdiction === j).id);
const groups = {};
let assessments = 0;
for (const act of c.conduct.acts) {
  for (const cls of [...c.conduct.victimClasses, ...c.conduct.protectedClasses]) {
    for (const identified of IDENTIFIED) {
      for (const zone of groupZones) {
        let h = 2166136261;
        for (let bits = 0; bits < (1 << WITNESSES.length); bits++) {
          const witnesses = WITNESSES.filter((_, i) => bits & (1 << i));
          h = foldAssessment(h, assess(c, { act, victim: { class: cls }, zone, witnesses, identified }));
          assessments++;
        }
        groups[`${act}/${cls}/${identified}/${zone}`] = h.toString(16).padStart(8, '0');
      }
    }
  }
}

const zoneWarrants = {};
for (const z of zones) zoneWarrants[z.id] = assess(c, { act: 'rob', victim: { class: 'civilian' }, zone: z.id, witnesses: ['coach_guard'], identified: 'description' }).warrant;

// ---- scenarios ----

// What a trigger would play now, without changing the world.
function preview(w, trigger) {
  const copy = new World(c, w.journal.slice());
  const from = copy.journal.length;
  copy._trigger(trigger);
  return copy.journal.slice(from).map(e => ({ reaction: e.data.reaction, items: e.data.items }));
}

function assessment(a) {
  return { severity: a.severity || 0, warrant: a.warrant, harm: a.harm, trust: a.trust, needsAck: a.needsAck };
}

function run(w, step) {
  switch (step.op) {
    case 'record': {
      const r = w.recordConduct(step.input);
      return r.fail ? { fail: true, restart: r.restart } : { id: r.id, assess: assessment(r.assess) };
    }
    case 'enter': return { played: w.enterZone(step.zone) };
    case 'start': return { played: w.startMission(step.mission).reactions };
    case 'stage': w.reachStage(step.stage); return {};
    case 'approach': w.chooseApproach(step.approach); return {};
    case 'choose': w.choose(step.flag, step.value); return {};
    case 'complete': w.completeMission(); return {};
    case 'play': playOne(w, step.mission); return {};
    case 'fail': { const r = w.failMission(step.reason); return { restartAt: r.restartAt }; }
    case 'ledger': w.addLedger(step.entry); return {};
    default: throw new Error(`unknown op ${step.op}`);
  }
}

function answer(w, result) {
  return {
    ...result,
    journalLength: w.journal.length,
    owed: w.pendingAcks().map(i => i.id),
    atMercy: preview(w, 'zone:mercy'),
    atStart: preview(w, 'missionStart'),
    warrants: w.value('warrants.count'),
    restitution: w.score('restitution'),
    trust: Object.fromEntries(PEOPLE.map(p => [p, w.score('trust', p)]))
  };
}

const kill = (over = {}) => ({ op: 'record', input: { act: 'kill', victim: { class: 'civilian' }, zone: 'valley', witnesses: ['rosa'], identified: 'named', ...over } });
const act = (name, cls, over = {}) => ({ op: 'record', input: { act: name, victim: { class: cls }, zone: 'valley', witnesses: [], identified: 'none', ...over } });
const stage = s => ({ op: 'stage', stage: s });
const enter = z => ({ op: 'enter', zone: z });
const start = m => ({ op: 'start', mission: m });

const SCENARIOS = [
  { name: 'killing_in_mission', stopAfter: 'P02', steps: [start('C1_01'), kill()] },
  { name: 'killing_in_free_roam', stopAfter: 'C1_01', steps: [kill()] },
  {
    name: 'coach_robbery', stopAfter: 'P02',
    steps: [start('C1_01'), enter('valley'), { op: 'approach', approach: 'switchback' }, stage('plan'), stage('ride'), stage('stop_coach'),
      act('rob', 'security', { witnesses: ['coach_guard'], identified: 'description' }), stage('allocate'), stage('supper'),
      { op: 'choose', flag: 'c1_01.wage_packets', value: 'returned' }, { op: 'complete' }, enter('mercy'),
      { op: 'play', mission: 'C1_02' }, enter('mercy'), { op: 'play', mission: 'C1_03' }, enter('mercy')]
  },
  {
    name: 'above_the_missions_limit', stopAfter: 'P02',
    steps: [start('C1_01'), act('kill', 'security', { witnesses: ['bea'], identified: 'description' }), { op: 'approach', approach: 'switchback' },
      { op: 'choose', flag: 'c1_01.wage_packets', value: 'returned' }, { op: 'complete' }, enter('mercy')]
  },
  { name: 'nell_then_the_rest', stopAfter: 'C1_01', steps: [kill({ witnesses: ['nell'] }), act('assault', 'worker'), enter('valley'), enter('mercy'), enter('mercy')] },
  { name: 'mission_start_remark', stopAfter: 'C1_01', steps: [act('assault', 'civilian'), start('C1_02'), enter('mercy')] },
  {
    name: 'protected_people', stopAfter: 'C1_01',
    steps: [{ op: 'record', input: { act: 'assault', victim: { id: 'nell' }, zone: 'mercy' } }, { op: 'record', input: { act: 'assault', victim: { id: 'greta', class: 'civilian' }, zone: 'mercy' } },
      start('C1_02'), { op: 'record', input: { act: 'kill', victim: { id: 'june' }, zone: 'valley' } }]
  },
  {
    name: 'restart_discards', stopAfter: 'P02',
    steps: [start('C1_01'), enter('valley'), { op: 'approach', approach: 'switchback' }, stage('plan'), stage('ride'), stage('stop_coach'), kill(), { op: 'fail', reason: 'amos_incapacitated' }]
  },
  {
    name: 'robbed_and_repaid', stopAfter: 'C2_02',
    steps: [act('rob', 'civilian'), { op: 'ledger', entry: { track: 'restitution', kind: 'stolen_property_returned', amount: 10, harm: '$last' } },
      act('rob', 'civilian'), { op: 'ledger', entry: { track: 'restitution', kind: 'stolen_property_returned', amount: 2, harm: '$last' } }, enter('mercy')]
  },
  {
    name: 'payroll_injuries', stopAfter: 'C4_02', approaches: { C4_02: 'armed' },
    steps: [start('C4_03'), enter('rail_corridor'), stage('reroute'), stage('gate'), stage('workers'),
      act('assault', 'worker', { zone: 'rail_corridor', witnesses: ['bea'], identified: 'description' }), stage('cash'), { op: 'complete' }, { op: 'play', mission: 'C4_04' }]
  },
  { name: 'after_bea', stopAfter: 'C4_05', steps: [act('assault', 'civilian', { witnesses: ['tom'] }), act('horse_theft', 'worker'), kill({ witnesses: ['silas'] }), enter('mercy')] },
  { name: 'bea_writes_it_down', stopAfter: 'C1_02', steps: [act('assault', 'civilian', { witnesses: ['tom'] }), act('theft', 'worker'), enter('mercy')] },
  { name: 'beyond_the_county', stopAfter: 'C1_02', steps: [act('rob', 'lawman', { zone: 'high_country', witnesses: ['tom'], identified: 'named' }), act('kill', 'security', { witnesses: ['silas', 'june'], identified: 'named' }), act('kill', 'hostile', { witnesses: ['nell'], identified: 'named' })] }
];

const scenarios = SCENARIOS.map(s => {
  const w = runCampaign(c, { stopAfter: s.stopAfter, approaches: s.approaches });
  const before = answer(w, {});
  let last = null;
  const steps = s.steps.map(raw => {
    const step = JSON.parse(JSON.stringify(raw));
    if (step.entry && step.entry.harm === '$last') step.entry.harm = `harm.conduct_${last}`;
    let result;
    try { result = run(w, step); } catch (e) {
      if (!(e instanceof WorldError)) throw e;
      console.error(`${s.name}: ${e.message}`); process.exit(1);
    }
    if (result.id) last = result.id;
    return { ...step, expect: answer(w, result) };
  });
  const cots = w.resolve('mercy.reading_room.cots');
  return { name: s.name, stopAfter: s.stopAfter, approaches: s.approaches || {}, before, steps, end: { warrantBoard: w.resolve('county_seat.warrant_board').id, injuries: w.flag('c4_03.injuries') ?? null, cots: cots ? cots.id : null } };
});

const out = path.resolve(__dirname, '..', '..', 'Source', 'TNWKStory', 'Private', 'Conduct', 'Tests', 'conduct-golden.json');
const fixture = {
  description: 'Generated by world-state/tools/make-conduct-fixture.js from world-state/src. Never edit by hand.',
  contentVersion: c.version,
  witnesses: WITNESSES,
  groups,
  zones: zoneWarrants,
  scenarios
};
fs.mkdirSync(path.dirname(out), { recursive: true });
fs.writeFileSync(out, `${JSON.stringify(fixture, null, 1)}\n`);
console.log(`wrote ${path.relative(process.cwd(), out)}: ${assessments} assessments in ${Object.keys(groups).length} groups, ${scenarios.length} scenarios, ${Math.round(fs.statSync(out).size / 1024)} KB`);
