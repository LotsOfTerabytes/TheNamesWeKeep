'use strict';
// Loads the content data, checks it against the schemas, then checks the things a schema
// cannot: cross-references, the calendar, fact ownership and the variant rules.

const fs = require('fs');
const path = require('path');
const { validate } = require('./schema-check');
const { VALUE_NAMES, expand } = require('./rules');

const ROOT = path.join(__dirname, '..');
const FILES = {
  world: 'content.schema.json#/$defs/worldFile',
  facts: 'content.schema.json#/$defs/factsFile',
  tracks: 'content.schema.json#/$defs/tracksFile',
  harms: 'content.schema.json#/$defs/harmsFile',
  calendar: 'content.schema.json#/$defs/calendarFile',
  conduct: 'content.schema.json#/$defs/conductFile',
  reactions: 'content.schema.json#/$defs/reactionsFile',
  outcomes: 'content.schema.json#/$defs/outcomesFile',
  arcs: 'content.schema.json#/$defs/arcsFile',
  objects: 'content.schema.json#/$defs/objectsFile',
  missions: 'mission.schema.json'
};

function loadSchemas(root = ROOT) {
  const dir = path.join(root, 'schema');
  const out = {};
  for (const f of fs.readdirSync(dir)) if (f.endsWith('.schema.json')) out[f] = JSON.parse(fs.readFileSync(path.join(dir, f), 'utf8'));
  return out;
}

function readRaw(root = ROOT) {
  const raw = {};
  for (const k of Object.keys(FILES)) raw[k] = JSON.parse(fs.readFileSync(path.join(root, 'data', `${k}.json`), 'utf8'));
  return raw;
}

function indexContent(raw) {
  const c = { raw };
  c.version = raw.world.contentVersion;
  c.aliases = raw.world.aliases;
  c.people = new Map(raw.world.people.map(p => [p.id, p]));
  c.groups = raw.world.groups;
  c.zones = new Map(raw.world.zones.map(z => [z.id, z]));
  c.facts = new Map(raw.facts.facts.map(f => [f.id, f]));
  c.missionList = raw.missions.missions;
  c.missions = new Map(c.missionList.map(m => [m.id, m]));
  c.tracks = new Map(raw.tracks.tracks.map(t => [t.id, t]));
  c.fund = raw.tracks.fund;
  c.harms = new Map(raw.harms.harms.map(h => [h.id, h]));
  c.claimants = new Set(raw.harms.claimants.map(x => x.id));
  c.calendar = raw.calendar;
  c.conduct = raw.conduct;
  c.reactions = raw.reactions.reactions;
  c.freezes = raw.outcomes.freezes;
  c.arcs = raw.arcs.arcs;
  c.objects = new Map(raw.objects.objects.map(o => [o.id, o]));

  // Every flag and where it comes from.
  c.flags = new Map();
  c.flagClashes = [];
  const addFlag = (id, def) => { if (c.flags.has(id)) c.flagClashes.push(id); c.flags.set(id, def); };
  for (const m of c.missionList) {
    for (const ch of m.choices || []) addFlag(ch.id, { kind: 'choice', source: m.id, options: ch.options, multi: Boolean(ch.multi), maxFromFlag: ch.maxFromFlag });
    if (m.approaches) addFlag(`${m.id.toLowerCase()}.approach`, { kind: 'approach', source: m.id, options: m.approaches.map(a => a.id) });
  }
  for (const f of c.freezes) addFlag(f.flag, { kind: 'freeze', source: f.at.mission, options: f.thresholds.map(t => t.value) });
  for (const p of c.calendar.promises) addFlag(p.flag, { kind: 'promise', source: p.evaluatedAt, options: [p.onTime, p.late] });

  const anc = new Map();
  c.ancestors = id => {
    if (anc.has(id)) return anc.get(id);
    anc.set(id, new Set()); // guards cycles
    const out = new Set();
    for (const p of (c.missions.get(id) || { prerequisites: [] }).prerequisites) {
      out.add(p);
      for (const x of c.ancestors(p)) out.add(x);
    }
    anc.set(id, out);
    return out;
  };
  return c;
}

const isKnower = (c, k) => k === 'player' || c.people.has(k) || Boolean(c.groups[k]);
const flagHas = (def, v) => def.options.some(o => o === v);

function checkCondition(c, k, where, errs) {
  if (!k || k === true) return;
  for (const x of k.all || []) checkCondition(c, x, where, errs);
  for (const x of k.any || []) checkCondition(c, x, where, errs);
  if (k.not) checkCondition(c, k.not, where, errs);
  if ('fact' in k && !c.facts.has(k.fact)) errs.push(`${where}: unknown fact '${k.fact}'`);
  if ('knows' in k && !isKnower(c, k.knows)) errs.push(`${where}: unknown knower '${k.knows}'`);
  if ('flag' in k) {
    const def = c.flags.get(k.flag);
    if (!def) errs.push(`${where}: unknown flag '${k.flag}'`);
    else {
      if ('eq' in k && !flagHas(def, k.eq)) errs.push(`${where}: flag '${k.flag}' can never be ${JSON.stringify(k.eq)}`);
      for (const v of k.in || []) if (!flagHas(def, v)) errs.push(`${where}: flag '${k.flag}' can never be ${JSON.stringify(v)}`);
    }
  }
  if ('mission' in k && !c.missions.has(k.mission)) errs.push(`${where}: unknown mission '${k.mission}'`);
  if ('band' in k) {
    const people = c.tracks.get('trust').people;
    if (k.band === 'trust' && !people.includes(k.person)) errs.push(`${where}: trust needs a tracked person, got '${k.person}'`);
    if (k.band !== 'trust' && k.person) errs.push(`${where}: only trust is per person`);
  }
  if ('value' in k && !VALUE_NAMES.includes(k.value)) errs.push(`${where}: unknown value '${k.value}'`);
}

function checkCampaign(c) {
  const errs = [];
  const req = c.missionList.filter(m => m.required);
  for (const id of c.flagClashes) errs.push(`flag '${id}' is declared more than once`);

  // Unique ids
  const dupes = (list, label) => { const seen = new Set(); for (const x of list) { if (seen.has(x)) errs.push(`duplicate ${label} '${x}'`); seen.add(x); } };
  dupes(c.missionList.map(m => m.id), 'mission');
  dupes(c.raw.facts.facts.map(f => f.id), 'fact');
  dupes(c.raw.objects.objects.map(o => o.id), 'object');

  // Missions
  for (const m of c.missionList) {
    const at = `mission ${m.id}`;
    for (const p of m.prerequisites) {
      if (!c.missions.has(p)) errs.push(`${at}: unknown prerequisite '${p}'`);
      else if (m.required && !c.missions.get(p).required) errs.push(`${at}: required mission depends on optional '${p}'`);
    }
    if (!c.zones.has(m.location.zone)) errs.push(`${at}: unknown zone '${m.location.zone}'`);
    for (const p of m.companions) if (!c.people.has(p)) errs.push(`${at}: unknown companion '${p}'`);
    const stages = new Set();
    for (const st of m.stages) { if (stages.has(st.id)) errs.push(`${at}: duplicate stage '${st.id}'`); stages.add(st.id); }
    const r = m.failure.restartFrom;
    if (r !== 'missionStart' && !m.stages.some(st => st.id === r && st.checkpoint)) errs.push(`${at}: restartFrom '${r}' is not a checkpoint stage`);
    if (m.window.earliest > m.window.latest) errs.push(`${at}: window ends before it starts`);
    if (m.continuous && m.freeRoamAfter !== 'closed') errs.push(`${at}: continuous missions must close free roam`);
    if (m.warnBefore && !m.continuous) errs.push(`${at}: warnBefore is for continuous sequences`);
    if (m.advanceOnComplete && m.advanceOnComplete < m.window.earliest) errs.push(`${at}: advanceOnComplete goes backwards`);
    for (const ch of m.choices || []) {
      if (ch.maxFromFlag && !c.flags.has(ch.maxFromFlag)) errs.push(`${at}: unknown maxFromFlag '${ch.maxFromFlag}'`);
    }
    for (const e of m.effects || []) {
      if (e.trigger.on === 'flag') {
        const def = c.flags.get(e.trigger.flag);
        if (!def) errs.push(`${at}: effect on unknown flag '${e.trigger.flag}'`);
        else if (!flagHas(def, e.trigger.eq)) errs.push(`${at}: effect waits for '${e.trigger.flag}' = ${JSON.stringify(e.trigger.eq)}, which can never happen`);
      }
      for (const l of e.ledger || []) {
        const t = c.tracks.get(l.track);
        if (!t.acceptedKinds.includes(l.kind)) errs.push(`${at}: '${l.kind}' does not count toward ${l.track}`);
        if (t.scope === 'person' && !t.people.includes(l.person)) errs.push(`${at}: ${l.track} entry needs a tracked person`);
        if (t.scope !== 'person' && l.person) errs.push(`${at}: ${l.track} is not per person`);
        if (t.harmRequired && !c.harms.has(l.harm)) errs.push(`${at}: restitution must name a declared harm, got '${l.harm}'`);
        if (!t.harmRequired && l.harm) errs.push(`${at}: only restitution names a harm`);
      }
      for (const f of e.fund || []) if (!c.fund.kinds.includes(f.kind)) errs.push(`${at}: unknown fund kind '${f.kind}'`);
    }
    for (const f of m.establishes || []) {
      const fact = c.facts.get(f);
      if (!fact) errs.push(`${at}: establishes unknown fact '${f}'`);
      else if (fact.establishedBy !== m.id) errs.push(`${at}: establishes '${f}', but facts.json says ${fact.establishedBy} owns it`);
    }
    for (const rv of m.reveals || []) {
      if (!c.facts.has(rv.fact)) errs.push(`${at}: reveals unknown fact '${rv.fact}'`);
      for (const k of rv.to) if (!isKnower(c, k)) errs.push(`${at}: reveals to unknown '${k}'`);
    }
    for (const o of m.nextConsequence.objects) if (!c.objects.has(o)) errs.push(`${at}: next consequence names unknown object '${o}'`);
  }

  // Facts: canon or owned by exactly one required mission that lists them.
  for (const f of c.facts.values()) {
    for (const k of [...(f.knownAtStart || []), ...(f.knownBy || [])]) if (!isKnower(c, k)) errs.push(`fact ${f.id}: unknown knower '${k}'`);
    if (f.establishedBy === 'canon') {
      if (f.knownBy) errs.push(`fact ${f.id}: canon facts use knownAtStart`);
      for (const m of c.missionList) if ((m.establishes || []).includes(f.id)) errs.push(`fact ${f.id}: canon, but ${m.id} tries to establish it`);
      continue;
    }
    const owner = c.missions.get(f.establishedBy);
    if (!owner) { errs.push(`fact ${f.id}: owner ${f.establishedBy} does not exist`); continue; }
    if (!owner.required) errs.push(`fact ${f.id}: owned by optional mission ${owner.id}`);
    if (!(owner.establishes || []).includes(f.id)) errs.push(`fact ${f.id}: ${owner.id} does not list it in establishes`);
    const others = c.missionList.filter(m => m.id !== owner.id && (m.establishes || []).includes(f.id));
    if (others.length) errs.push(`fact ${f.id}: established by more than one mission`);
  }
  for (const r of c.raw.facts.minimumPersistent) {
    const id = r.fact || r.knowledge.fact;
    const f = c.facts.get(id);
    if (!f) { errs.push(`minimum persistent '${r.requirement}': unknown fact '${id}'`); continue; }
    if (r.fact && (f.establishedBy === 'canon' || !c.missions.get(f.establishedBy).required)) errs.push(`minimum persistent '${r.requirement}': must be set by a required mission`);
    if (r.knowledge) {
      const m = c.missions.get(r.knowledge.by);
      const ok = m && m.required && (m.reveals || []).some(x => x.fact === id && expand(c, x.to).has(r.knowledge.knower));
      if (!ok) errs.push(`minimum persistent '${r.requirement}': ${r.knowledge.by} must reveal ${id} to ${r.knowledge.knower}`);
    }
  }

  // Calendar: prerequisites acyclic, every window reachable, parallel windows overlap, jumps skip nothing.
  const state = new Map();
  const order = [];
  const visit = (id, trail) => {
    if (state.get(id) === 2) return;
    if (state.get(id) === 1) { errs.push(`prerequisite cycle: ${[...trail, id].join(' > ')}`); return; }
    state.set(id, 1);
    for (const p of (c.missions.get(id) || { prerequisites: [] }).prerequisites) if (c.missions.has(p)) visit(p, [...trail, id]);
    state.set(id, 2);
    order.push(id);
  };
  for (const id of c.missions.keys()) visit(id, []);
  if (!errs.some(e => e.startsWith('prerequisite cycle'))) {
    const est = new Map();
    for (const id of order) {
      const m = c.missions.get(id);
      let d = m.window.earliest;
      for (const p of m.prerequisites) if (est.has(p) && est.get(p) > d) d = est.get(p);
      est.set(id, d);
      if (d > m.window.latest) errs.push(`mission ${id}: cannot start before ${d}, after its window closes on ${m.window.latest}`);
    }
    c.earliestStart = est;
    for (let i = 0; i < req.length; i++) {
      for (let j = i + 1; j < req.length; j++) {
        const a = req[i]; const b = req[j];
        if (c.ancestors(a.id).has(b.id) || c.ancestors(b.id).has(a.id)) continue;
        if (a.window.earliest > b.window.latest || b.window.earliest > a.window.latest) errs.push(`missions ${a.id} and ${b.id} can run in either order but their windows do not overlap`);
      }
    }
    for (const j of c.missionList.filter(m => m.advanceOnComplete)) {
      for (const m of req) {
        if (m.id === j.id || c.ancestors(j.id).has(m.id)) continue;
        if (m.window.latest < j.advanceOnComplete) errs.push(`mission ${j.id} jumps to ${j.advanceOnComplete}, past ${m.id}'s window (${m.window.latest}), and ${m.id} may still be unfinished`);
      }
    }
  }
  for (const m of req) {
    const ch = c.calendar.chapters.find(x => x.id === m.chapter);
    if (m.window.earliest < ch.window.earliest || m.window.latest > ch.window.latest) errs.push(`mission ${m.id}: window falls outside chapter ${m.chapter}`);
  }
  for (const p of c.calendar.promises) {
    if (!c.missions.has(p.madeIn)) errs.push(`promise ${p.id}: unknown mission '${p.madeIn}'`);
    const m = c.missions.get(p.evaluatedAt);
    if (!m) errs.push(`promise ${p.id}: unknown mission '${p.evaluatedAt}'`);
    else if (p.dueDate < m.window.earliest || p.dueDate > m.window.latest) errs.push(`promise ${p.id}: due date outside ${m.id}'s window, so it is always kept or always broken`);
  }

  // Tracks, harms, arcs, freezes
  for (const p of c.tracks.get('trust').people) if (!c.people.has(p)) errs.push(`trust: unknown person '${p}'`);
  for (const h of c.harms.values()) {
    if (!c.claimants.has(h.claimant)) errs.push(`harm ${h.id}: unknown claimant '${h.claimant}'`);
    if (h.activeFrom !== 'canon' && !c.missions.has(h.activeFrom)) errs.push(`harm ${h.id}: unknown mission '${h.activeFrom}'`);
  }
  for (const a of c.arcs) {
    for (const id of a.missions) {
      const m = c.missions.get(id);
      if (!m) errs.push(`arc ${a.id}: unknown mission '${id}'`);
      else if (m.required) errs.push(`arc ${a.id}: '${id}' must be optional`);
    }
    const end = c.missions.get(a.expiresBefore);
    if (!end || !end.required) errs.push(`arc ${a.id}: expiresBefore must be a required mission`);
  }
  for (const f of c.freezes) {
    if (!c.missions.has(f.at.mission)) errs.push(`freeze ${f.flag}: unknown mission '${f.at.mission}'`);
    for (const t of f.score) {
      if (t.flag && !c.flags.has(t.flag)) errs.push(`freeze ${f.flag}: unknown flag '${t.flag}'`);
      if (t.conductInMission && !c.missions.has(t.conductInMission)) errs.push(`freeze ${f.flag}: unknown mission '${t.conductInMission}'`);
      if (t.band === 'trust' && !c.tracks.get('trust').people.includes(t.person)) errs.push(`freeze ${f.flag}: trust needs a tracked person`);
    }
    const th = f.thresholds;
    th.forEach((t, i) => {
      if (i < th.length - 1 && t.min === undefined) errs.push(`freeze ${f.flag}: only the last threshold may omit min`);
      if (i === th.length - 1 && t.min !== undefined) errs.push(`freeze ${f.flag}: the last threshold must catch everything (no min)`);
      if (i > 0 && t.min !== undefined && t.min >= th[i - 1].min) errs.push(`freeze ${f.flag}: thresholds must descend`);
    });
  }

  // Conduct and reactions
  const k = c.conduct;
  for (const a of k.acts) for (const cl of k.victimClasses) if (!k.severity[a] || k.severity[a][cl] === undefined) errs.push(`conduct: no severity for ${a} against ${cl}`);
  for (const r of c.reactions) {
    if (r.trigger.startsWith('zone:') && !c.zones.has(r.trigger.slice(5))) errs.push(`reaction ${r.id}: unknown zone`);
    if (r.match.witnessedBy && !c.people.has(r.match.witnessedBy)) errs.push(`reaction ${r.id}: unknown witness`);
    checkCondition(c, r.match.when, `reaction ${r.id}`, errs);
  }
  for (const t of ['zone:mercy', 'missionStart']) {
    const ok = c.reactions.some(r => r.trigger === t && r.fallback && r.consumes === 'all' && r.match.minSeverity <= k.ackThreshold && !r.match.witnessedBy && !r.match.when);
    if (!ok) errs.push(`reactions: '${t}' needs a fallback that consumes everything at or above severity ${k.ackThreshold}`);
  }

  // World objects
  for (const o of c.objects.values()) {
    const at = `object ${o.id}`;
    if (!c.zones.has(o.zone)) errs.push(`${at}: unknown zone '${o.zone}'`);
    const ids = new Set();
    o.variants.forEach((v, i) => {
      if (ids.has(v.id)) errs.push(`${at}: duplicate variant '${v.id}'`);
      ids.add(v.id);
      const last = i === o.variants.length - 1;
      if (last && v.when) errs.push(`${at}: the last variant is the default and must not have a condition`);
      if (!last && !v.when) errs.push(`${at}: variant '${v.id}' has no condition, so later variants can never show`);
      checkCondition(c, v.when, `${at} variant ${v.id}`, errs);
    });
    for (const b of o.bindings || []) if (!VALUE_NAMES.includes(b)) errs.push(`${at}: unknown binding '${b}'`);
  }
  return errs;
}

function loadContent(root = ROOT) {
  const schemas = loadSchemas(root);
  const raw = readRaw(root);
  const errors = [];
  for (const [k, target] of Object.entries(FILES)) for (const e of validate(target, raw[k], schemas)) errors.push(`${k}.json ${e}`);
  if (errors.length) return { content: null, errors, schemas };
  const content = indexContent(raw);
  errors.push(...checkCampaign(content));
  return { content, errors, schemas };
}

module.exports = { loadContent, loadSchemas, readRaw, indexContent, checkCampaign, checkCondition, FILES, ROOT };
