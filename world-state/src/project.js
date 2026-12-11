'use strict';
// Builds story state by replaying the journal. Tolerant by design: an event this build does
// not understand is skipped with a warning, never fatal, so old and odd saves still load.

const { assess } = require('./conduct');
const { chapterForDate } = require('./rules');

function emptyState(c) {
  return {
    date: c.calendar.startDate,
    zone: null,
    active: null,
    stage: null,
    checkpoint: null,
    freeRoam: 'mercy',
    missions: new Map(),
    flags: new Map(),
    ledger: [],
    fund: [],
    conduct: [],
    acks: new Map(),
    zoneSeq: new Map(),
    arcsExpired: new Set(),
    lastSeq: 0,
    warnings: []
  };
}

function project(c, events, upto = Infinity) {
  const s = emptyState(c);
  for (const e of events) {
    if (e.seq > upto) break;
    s.lastSeq = e.seq;
    const d = e.data || {};
    const knownMission = id => {
      if (c.missions.has(id)) return true;
      s.warnings.push(`event ${e.seq}: unknown mission '${id}' ignored`);
      return false;
    };
    switch (e.type) {
      case 'GameStarted':
        s.date = d.startDate;
        break;
      case 'DateSet':
        s.date = d.date;
        break;
      case 'MissionStarted':
        if (!knownMission(d.mission)) break;
        s.active = d.mission;
        s.stage = null;
        s.missions.set(d.mission, 'active');
        break;
      case 'StageReached':
        if (d.mission !== s.active) break;
        s.stage = d.stage;
        if (d.checkpoint) s.checkpoint = { mission: d.mission, stage: d.stage, journalLength: e.seq };
        break;
      case 'ChoiceMade':
      case 'FlagFrozen':
        s.flags.set(d.flag, d.value);
        break;
      case 'LedgerEntry':
        s.ledger.push({ ...d, chapter: chapterForDate(c, e.date), seq: e.seq });
        break;
      case 'FundEntry':
        s.fund.push({ ...d, seq: e.seq });
        break;
      case 'MissionCompleted': {
        if (!knownMission(d.mission)) break;
        s.missions.set(d.mission, 'complete');
        if (s.active === d.mission) { s.active = null; s.stage = null; s.checkpoint = null; }
        s.freeRoam = c.missions.get(d.mission).freeRoamAfter;
        break;
      }
      case 'ConductRecorded':
        s.conduct.push({ ...d, seq: e.seq, date: e.date, assess: assess(c, d) });
        break;
      case 'Acknowledged':
        for (const id of d.items) s.acks.set(id, d.reaction);
        break;
      case 'ZoneEntered':
        s.zone = d.zone;
        s.zoneSeq.set(d.zone, e.seq);
        break;
      case 'ArcExpired': {
        s.arcsExpired.add(d.arc);
        const arc = c.arcs.find(a => a.id === d.arc);
        for (const id of arc ? arc.missions : []) if (s.missions.get(id) !== 'complete') s.missions.set(id, 'expired');
        break;
      }
      default:
        s.warnings.push(`event ${e.seq}: unknown type '${e.type}' ignored`);
    }
  }
  return s;
}

module.exports = { project };
