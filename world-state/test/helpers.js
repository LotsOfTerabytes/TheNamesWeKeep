'use strict';
const assert = require('node:assert/strict');
const { loadContent, indexContent, readRaw, checkCampaign } = require('../src/content');
const { World } = require('../src/world');

let cached;
function content() {
  if (!cached) {
    const r = loadContent();
    assert.deepEqual(r.errors, [], 'content must validate cleanly');
    cached = r.content;
  }
  return cached;
}

const freshRaw = () => JSON.parse(JSON.stringify(readRaw()));
const errorsFor = raw => checkCampaign(indexContent(raw));

// Required missions in a valid play order: by earliest possible start, then prerequisites.
function playOrder(c) {
  const topo = [];
  const seen = new Set();
  const visit = id => { if (seen.has(id)) return; seen.add(id); c.missions.get(id).prerequisites.forEach(visit); topo.push(id); };
  c.missionList.filter(m => m.required).forEach(m => visit(m.id));
  return topo.sort((a, b) => (c.earliestStart.get(a) < c.earliestStart.get(b) ? -1 : c.earliestStart.get(a) > c.earliestStart.get(b) ? 1 : topo.indexOf(a) - topo.indexOf(b)));
}

const DEFAULT_CHOICES = {
  'c1_01.wage_packets': 'returned', 'c1_02.wagon_lent': true, 'c1_02.farewell': 'honoured', 'c1_03.dane_answer': 'limited_truth',
  'c2_05.manner': 'plain', 'c3_02.amos_stance': 'accept_vote', 'c3_03.contribution': 'returned', 'c3_03.priority': 'people',
  'c4_05.protect': 'courier', 'c5_01.told_rosa': 'honest', 'c5_02.cargo': 'max', 'c6_01.manner': 'plain'
};
const DEFAULT_APPROACHES = { P02: 'intimidate', C1_01: 'switchback', C2_04: 'social', C4_02: 'quiet', E03: 'persuade' };

function playOne(w, id, opts = {}) {
  const m = w.c.missions.get(id);
  const choices = { ...DEFAULT_CHOICES, ...(opts.choices || {}) };
  const approaches = { ...DEFAULT_APPROACHES, ...(opts.approaches || {}) };
  w.startMission(id);
  w.enterZone(m.location.zone);
  opts.afterStart?.(w, id);
  if (m.approaches) w.chooseApproach(approaches[id] || m.approaches[0].id);
  for (const st of m.stages) {
    w.reachStage(st.id);
    if (opts.during && opts.during[`${id}:${st.id}`]) opts.during[`${id}:${st.id}`](w);
  }
  for (const ch of m.choices || []) {
    let v = choices[ch.id];
    if (ch.multi) v = v === undefined || v === 'max' ? ch.options.slice(0, w.flag(ch.maxFromFlag)) : v;
    else if (v === undefined) v = ch.options[0];
    w.choose(ch.id, v);
  }
  w.completeMission();
}

// Plays the campaign. opts: { choices, approaches, arcs: [missionIds], before: {id: fn}, during: {'ID:stage': fn}, stopAfter }
function runCampaign(c, opts = {}) {
  const w = World.newGame(c);
  const arcs = new Set(opts.arcs || []);
  for (const id of playOrder(c)) {
    if (opts.before && opts.before[id]) opts.before[id](w);
    playOne(w, id, opts);
    if (w.state().freeRoam !== 'closed') w.enterZone('mercy');
    let again = true;
    while (again) {
      again = false;
      for (const a of arcs) {
        if (w.status(a) !== 'complete' && w.whyNotStart(a).length === 0) { playOne(w, a, opts); w.enterZone('mercy'); again = true; }
      }
    }
    opts.after?.(w, id);
    if (id === opts.stopAfter) break;
  }
  return w;
}

const ALL_ARCS = ['A_ROSA_1', 'A_ROSA_2', 'A_PRICE_1', 'A_PRICE_2', 'A_TOM_1', 'A_TOM_2', 'A_SILAS_1', 'A_SILAS_2', 'A_BERTHA_1', 'A_BERTHA_2', 'A_SUBS_1', 'A_SUBS_2', 'A_GUARD_1', 'A_GUARD_2', 'A_GRAVES_1', 'A_GRAVES_2'];

const PROFILES = {
  generous: { arcs: ALL_ARCS },
  middling: { arcs: ['A_SUBS_1', 'A_SUBS_2'], choices: { 'c3_03.contribution': 'withheld' } },
  careless: {
    choices: {
      'c1_01.wage_packets': 'kept', 'c1_02.wagon_lent': false, 'c1_02.farewell': 'pressured', 'c1_03.dane_answer': 'lie',
      'c2_05.manner': 'hedging', 'c3_02.amos_stance': 'take_control', 'c3_03.contribution': 'withheld', 'c3_03.priority': 'cargo',
      'c4_05.protect': 'press', 'c5_01.told_rosa': 'delayed', 'c6_01.manner': 'excuses'
    },
    approaches: { C2_04: 'burglary', C4_02: 'armed', E03: 'confront' },
    before: { C1_04: w => w.advanceDays(30) }
  }
};

module.exports = { content, freshRaw, errorsFor, playOrder, playOne, runCampaign, ALL_ARCS, PROFILES, DEFAULT_CHOICES };
