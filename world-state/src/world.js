'use strict';
// The only way story state changes: every call appends events to the journal.
// There is deliberately no method that sets a fact.

const D = require('./dates');
const R = require('./rules');
const { project } = require('./project');
const { classify, assess } = require('./conduct');

const EVENT_VERSIONS = {
  GameStarted: 1, MissionStarted: 1, StageReached: 1, ChoiceMade: 1, FlagFrozen: 1, LedgerEntry: 1, FundEntry: 1,
  MissionCompleted: 1, ConductRecorded: 1, Acknowledged: 1, DateSet: 1, ZoneEntered: 1, ArcExpired: 1
};

class WorldError extends Error {}

class World {
  constructor(content, journal = []) {
    this.c = content;
    this.journal = journal;
    this._state = null;
  }

  static newGame(content) {
    const w = new World(content);
    w._append('GameStarted', { contentVersion: content.version, startDate: content.calendar.startDate }, content.calendar.startDate);
    return w;
  }

  // ---- reading ----
  state() { return this._state || (this._state = project(this.c, this.journal)); }
  stateAt(seq) { return project(this.c, this.journal, seq); }
  beat() { return R.beat(this.c, this.state()); }
  facts() { return R.facts(this.c, this.state()); }
  knows(knower, fact) { return R.knows(this.c, this.state(), knower, fact); }
  flag(id) { return this.state().flags.get(id); }
  status(id) { return R.missionStatus(this.c, this.state(), id); }
  band(track, person) { return R.band(this.c, this.state(), track, person); }
  score(track, person) { return R.score(this.c, this.state(), track, person); }
  value(name) { return R.value(this.c, this.state(), name); }
  check(cond) { return R.evalCond(this.c, this.state(), cond); }
  protagonist() { return R.protagonist(this.c, this.state()); }
  chapter() { return R.chapterForDate(this.c, this.state().date); }
  pendingAcks() { return R.pendingAcks(this.c, this.state()); }

  // Which variant of a world object shows right now.
  resolve(objectId) {
    const o = this.c.objects.get(objectId);
    if (!o) throw new WorldError(`Unknown object '${objectId}'`);
    const s = this.state();
    const view = o.reveal === 'nextEntry' ? this.stateAt(s.zoneSeq.get(o.zone) || 0) : s;
    return o.variants.find(v => !v.when || R.evalCond(this.c, view, v.when));
  }

  // ---- calendar ----
  ceiling(exclude) { return R.ceiling(this.c, this.state(), exclude); }

  whyNotStart(id) {
    const c = this.c; const s = this.state(); const m = c.missions.get(id);
    if (!m) return [`unknown mission '${id}'`];
    const why = [];
    const st = R.missionStatus(c, s, id);
    if (st === 'complete') why.push('already complete');
    if (st === 'expired') why.push('expired');
    if (s.active) why.push(`${s.active} is still running`);
    const missing = m.prerequisites.filter(p => s.missions.get(p) !== 'complete');
    if (missing.length) why.push(`needs ${missing.join(', ')} first`);
    if (!m.required && s.freeRoam === 'closed') why.push('free roam is closed');
    const start = D.later(s.date, m.window.earliest);
    if (start > m.window.latest) why.push(`its window closed on ${m.window.latest}`);
    const ceil = R.ceiling(c, s, id);
    if (start > ceil) why.push(`starting on ${start} would pass ${ceil}, the last day for an unfinished required mission`);
    return why;
  }

  available() { return this.c.missionList.filter(m => this.whyNotStart(m.id).length === 0).map(m => m.id); }

  expiringArcs(beforeMission) {
    const s = this.state();
    return this.c.arcs.filter(a => a.expiresBefore === beforeMission && !s.arcsExpired.has(a.id) && !a.missions.every(id => s.missions.get(id) === 'complete'));
  }

  // Free-roam time. The date stops at the ceiling; the day and night cycle can carry on.
  advanceDays(n) {
    const s = this.state();
    if (s.active) throw new WorldError(`${s.active} is running; mission time is authored`);
    if (s.freeRoam === 'closed') throw new WorldError('free roam is closed');
    const target = D.earlier(D.addDays(s.date, n), this.ceiling());
    if (target > s.date) this._append('DateSet', { date: target, cause: 'freeRoam' }, target);
    return this.state().date;
  }

  // ---- missions ----
  startMission(id) {
    const why = this.whyNotStart(id);
    if (why.length) throw new WorldError(`Cannot start ${id}: ${why.join('; ')}`);
    const c = this.c; const m = c.missions.get(id);
    const start = D.later(this.state().date, m.window.earliest);
    if (start !== this.state().date) this._append('DateSet', { date: start, cause: 'missionStart' }, start);
    for (const a of this.expiringArcs(id)) this._append('ArcExpired', { arc: a.id });
    const reactions = m.required ? this._trigger('missionStart') : [];
    this._append('MissionStarted', { mission: id });
    for (const p of c.calendar.promises) if (p.evaluatedAt === id) this._setFlag('FlagFrozen', p.flag, start <= p.dueDate ? p.onTime : p.late, { by: p.id });
    this._applyEffects(m, 'start');
    this._freeze(id, 'start');
    this._append('StageReached', { mission: id, stage: 'missionStart', checkpoint: true });
    return { date: start, reactions };
  }

  reachStage(stageId) {
    const s = this.state();
    if (!s.active) throw new WorldError('no mission is running');
    const st = this.c.missions.get(s.active).stages.find(x => x.id === stageId);
    if (!st) throw new WorldError(`${s.active} has no stage '${stageId}'`);
    this._append('StageReached', { mission: s.active, stage: stageId, checkpoint: Boolean(st.checkpoint) });
  }

  choose(flag, value) {
    const s = this.state();
    const def = this.c.flags.get(flag);
    if (!def || (def.kind !== 'choice' && def.kind !== 'approach')) throw new WorldError(`'${flag}' is not a player choice`);
    if (s.active !== def.source) throw new WorldError(`'${flag}' belongs to ${def.source}, which is not running`);
    if (s.flags.has(flag)) throw new WorldError(`'${flag}' is irreversible and was already chosen`);
    if (def.multi) {
      if (!Array.isArray(value) || new Set(value).size !== value.length) throw new WorldError(`'${flag}' takes a list of distinct options`);
      for (const v of value) if (!def.options.includes(v)) throw new WorldError(`'${v}' is not an option for '${flag}'`);
      const max = def.maxFromFlag ? s.flags.get(def.maxFromFlag) : def.options.length;
      if (value.length > max) throw new WorldError(`'${flag}' allows ${max} here`);
    } else if (!def.options.some(o => o === value)) throw new WorldError(`${JSON.stringify(value)} is not an option for '${flag}'`);
    this._setFlag('ChoiceMade', flag, value);
  }

  chooseApproach(approachId) {
    const s = this.state();
    if (!s.active) throw new WorldError('no mission is running');
    this.choose(`${s.active.toLowerCase()}.approach`, approachId);
  }

  completeMission() {
    const s = this.state();
    if (!s.active) throw new WorldError('no mission is running');
    const m = this.c.missions.get(s.active);
    const missing = (m.choices || []).filter(ch => !s.flags.has(ch.id)).map(ch => ch.id);
    if (missing.length) throw new WorldError(`${m.id} cannot complete before ${missing.join(', ')}`);
    this._applyEffects(m, 'complete');
    this._freeze(m.id, 'complete');
    this._append('MissionCompleted', { mission: m.id });
    if (m.advanceOnComplete) this._append('DateSet', { date: m.advanceOnComplete, cause: 'jump' }, m.advanceOnComplete);
  }

  // Restart from the latest checkpoint: everything after it never happened.
  failMission(reason) {
    const s = this.state();
    if (!s.active || !s.checkpoint) throw new WorldError('no mission checkpoint to restart from');
    const cp = s.checkpoint;
    this.journal.length = cp.journalLength;
    this._state = null;
    return { restartAt: cp.stage, mission: cp.mission, reason };
  }

  // Leave a running companion mission. Everything since it started never happened, as with a restart, and the
  // mission is offered again while its window and its arc allow. Required missions cannot be abandoned.
  abandonMission() {
    const s = this.state();
    if (!s.active) throw new WorldError('no mission is running');
    const m = this.c.missions.get(s.active);
    if (m.required) throw new WorldError(`${m.id} is required and cannot be abandoned`);
    let at = -1;
    for (let i = this.journal.length - 1; i >= 0; i--) {
      const e = this.journal[i];
      if (e.type === 'MissionStarted' && e.data.mission === m.id) { at = i; break; }
    }
    if (at < 0) throw new WorldError(`no start recorded for ${m.id}`);
    this.journal.length = at;
    this._state = null;
    return { abandoned: m.id };
  }

  // ---- ledgers reported by gameplay (optional objectives, hunting, repairs) ----
  addLedger(entry) {
    const t = this.c.tracks.get(entry.track);
    if (!t) throw new WorldError(`unknown track '${entry.track}'`);
    if (!t.acceptedKinds.includes(entry.kind)) throw new WorldError(`'${entry.kind}' does not count toward ${entry.track}`);
    if (t.scope === 'person' && !t.people.includes(entry.person)) throw new WorldError(`${entry.track} needs a tracked person`);
    if (t.harmRequired && !R.harmsActive(this.c, this.state()).has(entry.harm)) throw new WorldError(`restitution must repay an active harm; '${entry.harm}' is not one`);
    if (!Number.isInteger(entry.amount)) throw new WorldError('amount must be a whole number');
    this._append('LedgerEntry', { ...entry, source: entry.source || 'gameplay' });
  }

  addFund(entry) {
    if (!this.c.fund.kinds.includes(entry.kind)) throw new WorldError(`unknown fund kind '${entry.kind}'`);
    this._append('FundEntry', { ...entry, source: entry.source || 'gameplay' });
  }

  // ---- conduct: the same call from a mission or from free roam ----
  recordConduct(input) {
    const c = this.c; const s = this.state();
    const cls = classify(c, input.victim);
    const item = {
      act: input.act,
      victim: { ...(input.victim.id ? { id: input.victim.id } : {}), class: cls },
      zone: input.zone,
      witnesses: input.witnesses || [],
      identified: input.identified || 'none'
    };
    if (!c.conduct.acts.includes(item.act)) throw new WorldError(`unknown act '${item.act}'`);
    if (!c.conduct.protectedClasses.includes(cls) && !c.conduct.victimClasses.includes(cls)) throw new WorldError(`unknown victim class '${cls}'`);
    if (c.conduct.protectedClasses.includes(cls)) {
      // Attacks on protected people fail and restart; nothing is recorded.
      return { fail: true, restart: s.active ? c.conduct.restart.inMission : c.conduct.restart.freeRoam };
    }
    const id = `cd${this.journal.length + 1}`;
    this._append('ConductRecorded', { id, ...item, mission: s.active || null });
    return { id, assess: assess(c, item) };
  }

  // ---- arriving somewhere: reveals pending variants and plays owed reactions ----
  enterZone(zone) {
    if (!this.c.zones.has(zone)) throw new WorldError(`unknown zone '${zone}'`);
    this._append('ZoneEntered', { zone });
    return this._trigger(`zone:${zone}`);
  }

  // ---- internals ----
  _trigger(name) {
    const c = this.c;
    let pending = R.pendingAcks(c, this.state());
    if (!pending.length) return [];
    const played = [];
    const scenes = c.reactions.filter(r => r.trigger === name && !r.fallback).sort((a, b) => b.priority - a.priority);
    for (const r of scenes) {
      const s = this.state();
      const hits = pending.filter(i => i.assess.severity >= r.match.minSeverity
        && (!r.match.witnessedBy || i.witnesses.includes(r.match.witnessedBy))
        && (!r.match.when || R.evalCond(c, s, r.match.when)));
      if (!hits.length) continue;
      const items = r.consumes === 'one' ? [hits[0]] : hits;
      this._append('Acknowledged', { reaction: r.id, items: items.map(i => i.id) });
      played.push(r.id);
      pending = pending.filter(i => !items.includes(i));
      break; // one authored scene per arrival; the fallback covers the rest
    }
    const fb = c.reactions.find(r => r.trigger === name && r.fallback);
    const rest = fb ? pending.filter(i => i.assess.severity >= fb.match.minSeverity) : [];
    if (rest.length) {
      this._append('Acknowledged', { reaction: fb.id, items: rest.map(i => i.id) });
      played.push(fb.id);
    }
    return played;
  }

  _setFlag(type, flag, value, extra = {}) {
    this._append(type, { flag, value, ...extra });
    for (const m of this.c.missionList) {
      for (const e of m.effects || []) {
        const t = e.trigger;
        if (t.on !== 'flag' || t.flag !== flag) continue;
        if (Array.isArray(value) ? value.includes(t.eq) : value === t.eq) this._emit(m.id, e);
      }
    }
  }

  _applyEffects(m, on) {
    for (const e of m.effects || []) if (e.trigger.on === on) this._emit(m.id, e);
  }

  _emit(source, effect) {
    for (const l of effect.ledger || []) this._append('LedgerEntry', { ...l, source });
    for (const f of effect.fund || []) this._append('FundEntry', { ...f, source });
  }

  _freeze(missionId, on) {
    for (const f of this.c.freezes) {
      if (f.at.mission === missionId && f.at.on === on) this._setFlag('FlagFrozen', f.flag, R.evalFreeze(this.c, this.state(), f), { by: 'freeze' });
    }
  }

  _append(type, data, date) {
    if (!EVENT_VERSIONS[type]) throw new WorldError(`unknown event type '${type}'`);
    const d = date || this.state().date;
    this.journal.push({ seq: this.journal.length + 1, type, v: EVENT_VERSIONS[type], date: d, data });
    this._state = null;
  }
}

module.exports = { World, WorldError, EVENT_VERSIONS };
