'use strict';
// Save files: the journal plus a physical snapshot, versioned and checksummed.
// Loading never trusts anything derived; it replays the journal against current content.

const crypto = require('crypto');
const { World, EVENT_VERSIONS } = require('./world');
const { validate } = require('./schema-check');
const R = require('./rules');

const FORMAT = 'tnwk.save';
const CURRENT_VERSION = 1;

// Shipped migrations, oldest first. Each upgrades the whole file by one version and must
// have a golden save of its 'from' version in fixtures/saves/. Empty while v1 is current.
const MIGRATIONS = [];
// Per event type: [{ from, to, run(data) }], for when one event's data layout changes.
const UPCASTERS = {};

const KNOWN_TOP = ['format', 'schemaVersion', 'contentVersion', 'build', 'savedAt', 'summary', 'journal', 'physical', 'ext', 'checksum'];

function canonical(v) {
  if (Array.isArray(v)) return `[${v.map(canonical).join(',')}]`;
  if (v && typeof v === 'object') return `{${Object.keys(v).sort().map(k => `${JSON.stringify(k)}:${canonical(v[k])}`).join(',')}}`;
  return JSON.stringify(v);
}
function checksumOf(save) {
  const { checksum, ...rest } = save; // eslint-disable-line no-unused-vars
  return `sha256:${crypto.createHash('sha256').update(canonical(rest)).digest('hex')}`;
}

function summarize(world, playSeconds) {
  const s = world.state();
  const label = s.active ? `${s.active}, ${world.c.missions.get(s.active).title}` : `Free roam, ${R.chapterForDate(world.c, s.date)}`;
  return { storyDate: s.date, chapter: R.chapterForDate(world.c, s.date), protagonist: world.protagonist(), label, ...(playSeconds != null ? { playSeconds } : {}) };
}

function makeSave(world, opts = {}) {
  const save = {
    format: FORMAT,
    schemaVersion: CURRENT_VERSION,
    contentVersion: world.c.version,
    build: opts.build || 'reference',
    savedAt: opts.savedAt || new Date().toISOString(),
    summary: summarize(world, opts.playSeconds),
    journal: world.journal.map(e => ({ ...e, data: { ...e.data } })),
    physical: opts.physical || { player: { zone: world.state().zone || 'mercy' }, entities: {} },
    ...(opts.ext && Object.keys(opts.ext).length ? { ext: opts.ext } : {})
  };
  save.checksum = checksumOf(save);
  return save;
}

function applyAliases(content, journal, warnings) {
  const mAlias = content.aliases.missions; const fAlias = content.aliases.flags;
  for (const e of journal) {
    const d = e.data || {};
    for (const key of ['mission', 'source']) if (d[key] && mAlias[d[key]]) { warnings.push(`event ${e.seq}: mission ${d[key]} renamed to ${mAlias[d[key]]}`); d[key] = mAlias[d[key]]; }
    if (d.flag && fAlias[d.flag]) { warnings.push(`event ${e.seq}: flag ${d.flag} renamed to ${fAlias[d.flag]}`); d.flag = fAlias[d.flag]; }
  }
}

// opts: { migrations, upcasters, currentVersion, schemas, allowChecksumMismatch }
function loadSave(content, input, opts = {}) {
  const migrations = opts.migrations || MIGRATIONS;
  const upcasters = opts.upcasters || UPCASTERS;
  const current = opts.currentVersion || CURRENT_VERSION;
  const warnings = [];
  let save;
  try { save = typeof input === 'string' ? JSON.parse(input) : JSON.parse(JSON.stringify(input)); } catch (e) { return { ok: false, error: 'unreadable', message: 'The save file is not valid JSON.' }; }
  if (!save || save.format !== FORMAT) return { ok: false, error: 'format', message: 'This is not a save file for this game.' };
  if (typeof save.schemaVersion !== 'number') return { ok: false, error: 'format', message: 'The save file has no version.' };
  if (save.checksum !== checksumOf(save)) {
    if (!opts.allowChecksumMismatch) return { ok: false, error: 'checksum', message: 'The save file is damaged. Try the backup slot.' };
    warnings.push('checksum mismatch accepted');
  }
  if (save.schemaVersion > current) return { ok: false, error: 'newer', message: `This save was made by a newer version of the game (format ${save.schemaVersion}). Update the game to load it.` };

  // Step-by-step migration, never skipping a version.
  while (save.schemaVersion < current) {
    const m = migrations.find(x => x.from === save.schemaVersion);
    if (!m) return { ok: false, error: 'migration', message: `No migration from save format ${save.schemaVersion}.` };
    save = m.run(save);
    save.schemaVersion = m.to;
    warnings.push(`migrated save format ${m.from} to ${m.to}`);
  }

  // Keep what this build does not understand.
  const ext = { ...(save.ext || {}) };
  for (const k of Object.keys(save)) if (!KNOWN_TOP.includes(k)) { ext[k] = save[k]; delete save[k]; warnings.push(`kept unknown field '${k}' aside`); }

  // Upcast old event layouts, drop event types this build cannot interpret.
  const journal = [];
  for (const e of save.journal || []) {
    let ev = { ...e, data: { ...e.data } };
    for (const u of upcasters[ev.type] || []) if (ev.v === u.from) { ev.data = u.run(ev.data); ev.v = u.to; }
    if (!EVENT_VERSIONS[ev.type]) { warnings.push(`event ${ev.seq}: type '${ev.type}' is not part of the story journal and was dropped`); continue; }
    if (ev.v > EVENT_VERSIONS[ev.type]) return { ok: false, error: 'newer', message: `Event '${ev.type}' version ${ev.v} is newer than this build.` };
    journal.push(ev);
  }
  journal.forEach((e, i) => { e.seq = i + 1; });
  applyAliases(content, journal, warnings);

  if (opts.schemas) {
    const errs = validate('save.schema.json', { ...save, journal, ext: undefined, checksum: save.checksum }, opts.schemas).filter(x => !x.includes('$.ext'));
    if (errs.length) return { ok: false, error: 'schema', message: 'The save file layout is not valid.', details: errs };
  }

  const world = new World(content, journal);
  warnings.push(...world.state().warnings);
  return { ok: true, world, physical: save.physical, ext, warnings, contentVersion: save.contentVersion };
}

module.exports = { makeSave, loadSave, checksumOf, canonical, CURRENT_VERSION, FORMAT, MIGRATIONS, UPCASTERS };
