'use strict';
// One rulebook for every act, in a mission or in free roam.
// assess() deliberately never reads which mission an act happened in.

function classify(c, victim) {
  if (victim && victim.id && c.people.has(victim.id)) {
    const p = c.people.get(victim.id);
    if (p.protection !== 'none') return p.protection;
  }
  return victim ? victim.class : undefined;
}

function assess(c, item) {
  // Strip mission context so it cannot influence the result, even by accident.
  const { mission, ...act } = item; // eslint-disable-line no-unused-vars
  const k = c.conduct;
  const cls = act.victim.class;
  if (k.protectedClasses.includes(cls)) return { protected: true, severity: null, warrant: false, harm: 0, trust: {}, needsAck: false };
  const row = k.severity[act.act];
  const severity = row ? row[cls] : undefined;
  if (severity === undefined) return { protected: false, severity: 0, warrant: false, harm: 0, trust: {}, needsAck: false, unknown: true };

  const zone = c.zones.get(act.zone);
  const witnesses = act.witnesses || [];
  const warrant = severity >= k.warrant.minSeverity
    && k.warrant.identified.includes(act.identified)
    && (!k.warrant.requiresWitness || witnesses.length > 0)
    && Boolean(zone) && k.warrant.jurisdictions.includes(zone.jurisdiction)
    && !k.warrant.excludeClasses.includes(cls);
  const harm = k.harm.classes.includes(cls) ? (k.harm.value[act.act] || 0) : 0;

  const trust = {};
  const trustPeople = c.tracks.get('trust').people;
  const exempt = p => (k.witnessTrust.exempt[p] || []).includes(cls);
  if (severity >= k.witnessTrust.fromSeverity) {
    for (const w of witnesses) if (trustPeople.includes(w) && !exempt(w)) trust[w] = -(severity - k.witnessTrust.offset);
  }
  if (severity >= k.gossip.minSeverity && k.gossip.identified.includes(act.identified)) {
    for (const p of trustPeople) if (!(p in trust) && !exempt(p)) trust[p] = k.gossip.amount;
  }
  return { protected: false, severity, warrant, harm, trust, needsAck: severity >= k.ackThreshold };
}

module.exports = { classify, assess };
