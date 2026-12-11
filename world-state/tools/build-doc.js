'use strict';
// Builds docs/WORLD_STATE.html from the live content, the golden save and three full
// playthroughs, so the design doc can never disagree with the data.
// Usage: node tools/build-doc.js

const fs = require('fs');
const path = require('path');
const { loadContent } = require('../src/content');
const { loadSave } = require('../src/save');
const { EVENT_VERSIONS } = require('../src/world');
const { runCampaign, PROFILES } = require('../test/helpers');
const { condText } = require('./cond-text');

const ROOT = path.join(__dirname, '..');
const OUT = path.join(ROOT, '..', 'docs', 'WORLD_STATE.html');
const { content: c, errors } = loadContent();
if (errors.length) { console.error(errors.join('\n')); process.exit(1); }

const goldenFile = path.join(ROOT, 'fixtures', 'saves', 'v1', 'slice-wages-kept.json');
const golden = JSON.parse(fs.readFileSync(goldenFile, 'utf8'));
const gw = loadSave(c, golden).world;

const line = e => {
  const d = e.data;
  switch (e.type) {
    case 'GameStarted': return `content ${d.contentVersion}`;
    case 'DateSet': return `${d.date}, ${d.cause}`;
    case 'MissionStarted': case 'MissionCompleted': return d.mission;
    case 'StageReached': return `${d.mission} ${d.stage}${d.checkpoint ? ', checkpoint' : ''}`;
    case 'ChoiceMade': case 'FlagFrozen': return `${d.flag} = ${JSON.stringify(d.value)}`;
    case 'LedgerEntry': return `${d.track}${d.person ? ` (${d.person})` : ''} ${d.kind} ${d.amount > 0 ? '+' : ''}${d.amount}`;
    case 'FundEntry': return `${d.amount < 0 ? '−' : '+'}$${Math.abs(d.amount)} ${d.kind}${d.legitimate ? '' : ', not legitimate'}`;
    case 'ConductRecorded': return `${d.act}, ${d.victim.class}, ${d.identified}`;
    case 'ZoneEntered': return d.zone;
    case 'Acknowledged': return d.reaction;
    case 'ArcExpired': return d.arc;
    default: return '';
  }
};

const profiles = Object.entries(PROFILES).map(([name, p]) => {
  const w = runCampaign(c, p);
  const tracks = ['restitution', 'readiness', 'evidence', 'fund'];
  return {
    name,
    scores: Object.fromEntries(tracks.map(t => [t, [t === 'fund' ? w.value('fund.legitimate_income') : w.score(t), w.band(t)]])),
    nell: [w.score('trust', 'nell'), w.band('trust', 'nell')],
    silas: [w.score('trust', 'silas'), w.band('trust', 'silas')],
    frozen: Object.fromEntries(c.freezes.map(f => [f.flag, w.flag(f.flag)]).concat([['c1_04.press_promise', w.flag('c1_04.press_promise')]])),
    layer: w.resolve('mercy.layer').id,
    starts: Object.fromEntries(w.journal.filter(e => e.type === 'MissionStarted').map(e => [e.data.mission, e.date])),
    events: w.journal.length
  };
});

const testCount = fs.readdirSync(path.join(ROOT, 'test')).filter(f => f.endsWith('.test.js'))
  .reduce((n, f) => n + (fs.readFileSync(path.join(ROOT, 'test', f), 'utf8').match(/^test\(/gm) || []).length, 0);

const knowerText = list => (list || []).join(', ');
const D = {
  version: c.version,
  counts: {
    required: c.missionList.filter(m => m.required).length,
    optional: c.missionList.filter(m => !m.required).length,
    facts: c.facts.size,
    flags: c.flags.size,
    objects: c.objects.size,
    variants: [...c.objects.values()].reduce((a, o) => a + o.variants.length, 0),
    assets: [...c.objects.values()].flatMap(o => o.variants).filter(v => v.asset !== 'none').length,
    events: Object.keys(EVENT_VERSIONS).length,
    tests: testCount
  },
  chapters: c.calendar.chapters.map(ch => ({ id: ch.id, title: ch.title, e: ch.window.earliest, l: ch.window.latest })),
  missions: c.missionList.map(m => ({ id: m.id, t: m.title, ch: m.chapter, req: m.required, p: m.playable, e: m.window.earliest, l: m.window.latest, jump: m.advanceOnComplete || null, roam: m.freeRoamAfter, cont: Boolean(m.continuous) })),
  promise: c.calendar.promises[0],
  facts: [...c.facts.values()].map(f => ({ id: f.id, s: f.statement, by: f.establishedBy, v: f.value, k: knowerText(f.knownAtStart || f.knownBy) })),
  flags: [...c.flags].map(([id, f]) => ({ id, kind: f.kind, src: f.source, opts: f.options.map(o => String(o)).join(', ') })),
  objects: [...c.objects.values()].map(o => ({ id: o.id, zone: o.zone, reveal: o.reveal, kind: o.kind, d: o.description, v: o.variants.map(v => ({ id: v.id, a: v.asset, w: v.when ? condText(v.when) : 'otherwise' })) })),
  acts: c.conduct.acts,
  classes: c.conduct.victimClasses,
  severity: c.conduct.severity,
  ackThreshold: c.conduct.ackThreshold,
  reactions: c.reactions.map(r => ({ id: r.id, trigger: r.trigger, min: r.match.minSeverity, who: r.match.witnessedBy || '', when: r.match.when ? condText(r.match.when) : '', consumes: r.consumes, fallback: Boolean(r.fallback), scene: r.scene })),
  freezes: c.freezes.map(f => ({ flag: f.flag, at: `${f.at.mission} ${f.at.on}`, d: f.description, values: f.thresholds.map(t => t.value).join(', ') })),
  profiles,
  golden: {
    events: golden.journal.map(e => ({ seq: e.seq, date: e.date, type: e.type, text: line(e) })),
    reads: [
      ['Story date', gw.state().date],
      ['Ceiling for free roam', gw.ceiling()],
      ['bc1891.amos_barred_exit', String(gw.facts().get('bc1891.amos_barred_exit'))],
      ['Player knows it', String(gw.knows('player', 'bc1891.amos_barred_exit'))],
      ['Nell knows it', String(gw.knows('nell', 'bc1891.amos_barred_exit'))],
      ['c1_01.wage_packets', gw.flag('c1_01.wage_packets')],
      ['Restitution', gw.band('restitution')],
      ['Fund balance', `$${gw.value('fund.balance')}`],
      ['Warrants', String(gw.value('warrants.count'))],
      ['mercy.strongbox', gw.resolve('mercy.strongbox').id],
      ['mercy.fund_jar', gw.resolve('mercy.fund_jar').id],
      ['mercy.table.short_leg', gw.resolve('mercy.table.short_leg').id]
    ],
    excerpt: JSON.stringify({ ...golden, journal: golden.journal.slice(0, 3).concat(golden.journal.filter(e => e.type === 'ChoiceMade').slice(-1)) }, null, 2)
  },
  c1_01: JSON.stringify(c.missions.get('C1_01'), null, 2)
};

const tpl = fs.readFileSync(path.join(__dirname, 'doc-template.html'), 'utf8');
const json = JSON.stringify(D).replace(/</g, '\\u003c');
fs.writeFileSync(OUT, tpl.replace('/*__DATA__*/null', json));
console.log(`wrote ${path.relative(process.cwd(), OUT)} (${Math.round(fs.statSync(OUT).size / 1024)} KB)`);
