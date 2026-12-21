'use strict';
// Read-only questions about a projected state. Nothing in this file can change state.

const D = require('./dates');

const BANDS = ['low', 'mid', 'high'];

function cached(s, key, fn) {
  if (!s._cache) Object.defineProperty(s, '_cache', { value: new Map(), enumerable: false });
  if (!s._cache.has(key)) s._cache.set(key, fn());
  return s._cache.get(key);
}

function expand(c, list) {
  const out = new Set();
  for (const k of list || []) (c.groups[k] || [k]).forEach(p => out.add(p));
  return out;
}

// Facts are computed, never stored: canon facts plus those established by completed missions.
function facts(c, s) {
  return cached(s, 'facts', () => {
    const m = new Map();
    for (const f of c.facts.values()) {
      if (f.establishedBy === 'canon' || s.missions.get(f.establishedBy) === 'complete') m.set(f.id, f.value);
    }
    return m;
  });
}

function knows(c, s, knower, factId) {
  const f = c.facts.get(factId);
  if (!f || !facts(c, s).has(factId)) return false;
  if (expand(c, f.establishedBy === 'canon' ? f.knownAtStart : f.knownBy).has(knower)) return true;
  for (const m of c.missionList) {
    if (s.missions.get(m.id) !== 'complete') continue;
    for (const r of m.reveals || []) if (r.fact === factId && expand(c, r.to).has(knower)) return true;
  }
  return false;
}

function missionStatus(c, s, id) {
  if (s.missions.has(id)) return s.missions.get(id);
  const m = c.missions.get(id);
  if (!m) return 'locked';
  return m.prerequisites.every(p => s.missions.get(p) === 'complete') ? 'available' : 'locked';
}

// Required missions follow the authored order. Companion activity never advances that order.
function beat(c, s) {
  const required = c.missionList.filter(m => m.required);
  let latest = null;
  for (const [index, mission] of required.entries()) {
    const id = mission.id;
    if (s.active === id) return { mission: id, phase: 'Running', ordinal: 2 * index };
    if (s.missions.get(id) === 'complete') latest = { mission: id, phase: 'After', ordinal: 2 * index + 1 };
  }
  return latest;
}

function chapterForDate(c, date) {
  let ch = c.calendar.chapters[0].id;
  for (const x of c.calendar.chapters) if (x.window.earliest <= date) ch = x.id;
  return ch;
}

function protagonist(c, s) {
  if (s.active) {
    const p = c.missions.get(s.active).playable;
    if (p !== 'any') return p;
  }
  return facts(c, s).has('amos.executed') ? 'nell' : 'amos';
}

function harmsActive(c, s) {
  return cached(s, 'harms', () => {
    const m = new Map();
    for (const h of c.harms.values()) {
      const st = s.missions.get(h.activeFrom);
      if (h.activeFrom === 'canon' || st === 'active' || st === 'complete') m.set(h.id, { value: h.value, claimant: h.claimant, source: 'authored' });
    }
    for (const i of s.conduct) if (i.assess.harm) m.set(`harm.conduct_${i.id}`, { value: i.assess.harm, claimant: `victim of ${i.id}`, source: 'conduct' });
    return m;
  });
}

// Restitution only counts against a real, active harm, and never beyond what is still owed.
function restitutionPaid(c, s) {
  return cached(s, 'paid', () => {
    const t = c.tracks.get('restitution');
    const harms = harmsActive(c, s);
    const paid = new Map();
    for (const e of s.ledger) {
      if (e.track !== 'restitution' || !t.acceptedKinds.includes(e.kind)) continue;
      const h = harms.get(e.harm);
      if (!h) continue;
      const p = paid.get(e.harm) || 0;
      paid.set(e.harm, p + Math.max(0, Math.min(e.amount, h.value - p)));
    }
    return paid;
  });
}

function outstandingConductHarm(c, s) {
  const paid = restitutionPaid(c, s);
  let total = 0;
  for (const [id, h] of harmsActive(c, s)) if (h.source === 'conduct') total += h.value - (paid.get(id) || 0);
  return total;
}

function sumKind(s, track, kind) {
  return s.ledger.filter(e => e.track === track && e.kind === kind).reduce((a, e) => a + e.amount, 0);
}

function score(c, s, trackId, person) {
  if (trackId === 'fund') return value(c, s, 'fund.legitimate_income');
  return cached(s, `score:${trackId}:${person || ''}`, () => {
    const t = c.tracks.get(trackId);
    if (trackId === 'restitution') {
      // Repaying a harm the player caused in free roam only clears that debt; it never earns
      // credit, or robbing someone and paying them back would raise restitution.
      const harms = harmsActive(c, s);
      let total = 0;
      for (const [id, v] of restitutionPaid(c, s)) if (harms.get(id).source === 'authored') total += v;
      return t.subtractOutstandingConductHarm ? total - outstandingConductHarm(c, s) : total;
    }
    let total = 0;
    const used = new Map();
    for (const e of s.ledger) {
      if (e.track !== trackId) continue;
      if (t.scope === 'person' && e.person !== person) continue;
      if (!t.acceptedKinds.includes(e.kind)) continue;
      let amt = e.amount;
      const limit = t.capPerChapter && t.capPerChapter[e.kind];
      if (limit != null) {
        const key = `${e.kind}@${e.chapter}`;
        const u = used.get(key) || 0;
        amt = Math.max(0, Math.min(amt, limit - u));
        used.set(key, u + amt);
      }
      total += amt;
    }
    if (trackId === 'trust') for (const i of s.conduct) total += i.assess.trust[person] || 0;
    return total;
  });
}

function band(c, s, trackId, person) {
  const sc = score(c, s, trackId, person);
  const th = trackId === 'fund' ? c.fund.legitimateIncomeThresholds : c.tracks.get(trackId).thresholds;
  return sc >= th.high ? 'high' : sc >= th.mid ? 'mid' : 'low';
}

const VALUES = {
  'fund.balance': (c, s) => c.fund.openingBalance + s.fund.reduce((a, e) => a + e.amount, 0),
  'fund.legitimate_income': (c, s) => (c.fund.openingLegitimate ? c.fund.openingBalance : 0) + s.fund.filter(e => e.legitimate && e.amount > 0).reduce((a, e) => a + e.amount, 0),
  'warrants.count': (c, s) => s.conduct.filter(i => i.assess.warrant).length,
  'harm.outstanding': (c, s) => outstandingConductHarm(c, s),
  'restitution.score': (c, s) => score(c, s, 'restitution'),
  'readiness.score': (c, s) => score(c, s, 'readiness'),
  'evidence.score': (c, s) => score(c, s, 'evidence'),
  'readiness.seats': (c, s) => 12 + 4 * sumKind(s, 'readiness', 'wagon_repaired'),
  'readiness.food_days': (c, s) => 3 + 2 * sumKind(s, 'readiness', 'food_retained'),
  'readiness.routes': (c, s) => sumKind(s, 'readiness', 'route_surveyed') + (facts(c, s).has('altsite.established') ? 1 : 0)
};
const VALUE_NAMES = Object.keys(VALUES);
function value(c, s, name) {
  if (!VALUES[name]) throw new Error(`Unknown value '${name}'`);
  return VALUES[name](c, s);
}

function evalCond(c, s, k) {
  if (k === undefined || k === true) return true;
  if (k.all) return k.all.every(x => evalCond(c, s, x));
  if (k.any) return k.any.some(x => evalCond(c, s, x));
  if (k.not) return !evalCond(c, s, k.not);
  if ('knows' in k) return knows(c, s, k.knows, k.fact);
  if ('fact' in k) {
    const f = facts(c, s);
    if (!f.has(k.fact)) return false;
    return 'eq' in k ? f.get(k.fact) === k.eq : true;
  }
  if ('flag' in k) {
    if (!s.flags.has(k.flag)) return false;
    const v = s.flags.get(k.flag);
    if ('eq' in k) return Array.isArray(v) ? v.includes(k.eq) : v === k.eq;
    if (k.in) return k.in.includes(v);
    return true;
  }
  if ('mission' in k) {
    const st = missionStatus(c, s, k.mission);
    if (k.is) return st === k.is;
    if (k.in) return k.in.includes(st);
    return st === 'complete';
  }
  if ('band' in k) {
    const b = band(c, s, k.band, k.person);
    if (k.is) return b === k.is;
    if (k.atLeast) return BANDS.indexOf(b) >= BANDS.indexOf(k.atLeast);
    return true;
  }
  if ('value' in k) {
    const v = value(c, s, k.value);
    if ('lt' in k && !(v < k.lt)) return false;
    if ('gte' in k && !(v >= k.gte)) return false;
    return true;
  }
  if ('protagonist' in k) return protagonist(c, s) === k.protagonist;
  if ('date' in k) {
    if (k.date.from && s.date < k.date.from) return false;
    if (k.date.before && !(s.date < k.date.before)) return false;
    return true;
  }
  throw new Error(`Unknown condition ${JSON.stringify(k)}`);
}

// Frozen outcomes read the tracks once, at an authored point.
function evalFreeze(c, s, f) {
  let total = 0;
  for (const t of f.score) {
    if ('const' in t) total += t.const;
    else if ('band' in t) total += t.points[band(c, s, t.band, t.person)];
    else if ('flag' in t) total += s.flags.has(t.flag) ? (t.points[String(s.flags.get(t.flag))] || 0) : 0;
    else if ('conductInMission' in t) {
      const hit = s.conduct.some(i => i.mission === t.conductInMission && t.classes.includes(i.victim.class) && i.assess.severity >= t.minSeverity);
      if (hit) total += t.points;
    }
  }
  for (const th of f.thresholds) if (th.min === undefined || total >= th.min) return th.value;
  return f.thresholds[f.thresholds.length - 1].value;
}

// The latest date free roam may reach: no unfinished required mission may be left behind.
function ceiling(c, s, exclude) {
  let d = D.NEVER;
  for (const m of c.missionList) {
    if (!m.required || m.id === exclude || s.missions.get(m.id) === 'complete') continue;
    d = D.earlier(d, m.window.latest);
  }
  return d;
}

function acknowledged(c, s, item) {
  if (s.acks.has(item.id)) return true;
  if (item.mission && s.missions.get(item.mission) === 'complete') {
    const own = c.missions.get(item.mission).acknowledgesOwnConduct;
    if (own && item.assess.severity <= own.maxSeverity) return true;
  }
  return false;
}

function pendingAcks(c, s) {
  return s.conduct
    .filter(i => i.assess.needsAck && !acknowledged(c, s, i))
    .sort((a, b) => b.assess.severity - a.assess.severity || a.seq - b.seq);
}

module.exports = {
  BANDS, VALUE_NAMES, expand, facts, knows, missionStatus, beat, chapterForDate, protagonist, harmsActive,
  score, band, value, evalCond, evalFreeze, ceiling, acknowledged, pendingAcks
};
