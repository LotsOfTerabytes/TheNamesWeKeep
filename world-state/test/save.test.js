'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const path = require('path');
const { makeSave, loadSave, checksumOf } = require('../src/save');
const { loadSchemas, readRaw, indexContent } = require('../src/content');
const { validate } = require('../src/schema-check');
const { content, runCampaign, PROFILES } = require('./helpers');

const schemas = loadSchemas();
const reseal = s => { s.checksum = checksumOf(s); return s; };
const GOLDEN = path.join(__dirname, '..', 'fixtures', 'saves', 'v1', 'slice-wages-kept.json');

function snapshot(w) {
  const c = w.c;
  return {
    date: w.state().date,
    facts: [...w.facts()].sort(),
    flags: [...w.state().flags].sort(),
    bands: ['restitution', 'readiness', 'evidence', 'fund'].map(t => w.band(t)),
    trust: c.tracks.get('trust').people.map(p => w.score('trust', p)),
    objects: [...c.objects.keys()].map(id => w.resolve(id).id)
  };
}

test('a save matches its schema and round-trips to the same story state', () => {
  const w = runCampaign(content(), PROFILES.generous);
  const save = makeSave(w, { savedAt: '2026-12-09T00:00:00.000Z' });
  assert.deepEqual(validate('save.schema.json', save, schemas), []);
  const r = loadSave(content(), JSON.stringify(save), { schemas });
  assert.equal(r.ok, true, r.message);
  assert.deepEqual(snapshot(r.world), snapshot(w));
  assert.deepEqual(r.world.journal, w.journal);
});

test('a damaged file is refused with a plain message', () => {
  const save = makeSave(runCampaign(content(), { stopAfter: 'P02' }));
  save.journal[3].date = '1903-04-19';
  const r = loadSave(content(), save);
  assert.equal(r.error, 'checksum');
  assert.match(r.message, /damaged/);
  assert.equal(loadSave(content(), save, { allowChecksumMismatch: true }).ok, true);
});

test('a save from a newer build is refused, not misread', () => {
  const save = reseal({ ...makeSave(runCampaign(content(), { stopAfter: 'P01' })), schemaVersion: 2 });
  const r = loadSave(content(), save);
  assert.equal(r.error, 'newer');
  assert.match(r.message, /newer version of the game/);
});

test('old saves are migrated one version at a time, and a gap is an error', () => {
  const v1 = fs.readFileSync(GOLDEN, 'utf8');
  const toV2 = { from: 1, to: 2, run: s => ({ ...s, physical: { ...s.physical, entities: { ...s.physical.entities, 'weather.seed': { value: 7 } } } }) };
  const r = loadSave(content(), v1, { currentVersion: 2, migrations: [toV2] });
  assert.equal(r.ok, true, r.message);
  assert.ok(r.warnings.includes('migrated save format 1 to 2'));
  assert.deepEqual(r.physical.entities['weather.seed'], { value: 7 });
  const gap = loadSave(content(), v1, { currentVersion: 3, migrations: [toV2] });
  assert.equal(gap.error, 'migration');
});

test('an old event layout is upcast on load', () => {
  const save = makeSave(runCampaign(content(), { stopAfter: 'C1_01' }));
  const e = save.journal.find(x => x.type === 'LedgerEntry');
  const { track, ...rest } = e.data;
  e.v = 0; e.data = { ...rest, trk: track }; // pretend v0 called it 'trk'
  reseal(save);
  const upcasters = { LedgerEntry: [{ from: 0, to: 1, run: ({ trk, ...d }) => ({ ...d, track: trk }) }] };
  const r = loadSave(content(), save, { upcasters });
  assert.equal(r.ok, true, r.message);
  assert.equal(r.world.score('restitution'), 3);
});

test('fields this build does not know are kept, not lost', () => {
  const save = makeSave(runCampaign(content(), { stopAfter: 'P01' }));
  save.photoMode = { filter: 'none' };
  reseal(save);
  const r = loadSave(content(), save);
  assert.deepEqual(r.ext.photoMode, { filter: 'none' });
  assert.deepEqual(makeSave(r.world, { ext: r.ext }).ext.photoMode, { filter: 'none' });
});

test('a forged fact event is dropped and the facts stand', () => {
  const save = makeSave(runCampaign(content(), { stopAfter: 'C2_05' }));
  save.journal.push({ seq: save.journal.length + 1, type: 'FactSet', v: 1, date: '1903-07-10', data: { fact: 'nell.surname', value: 'Rook' } });
  save.facts = { 'nell.surname': 'Rook' };
  reseal(save);
  const r = loadSave(content(), save);
  assert.equal(r.ok, true);
  assert.equal(r.world.facts().get('nell.surname'), 'Duarte');
  assert.ok(r.warnings.some(w => w.includes("'FactSet'")));
});

test('the load-menu summary is never trusted', () => {
  const save = makeSave(runCampaign(content(), { stopAfter: 'P02' }));
  save.summary.storyDate = '1910-08-02';
  reseal(save);
  assert.equal(loadSave(content(), save).world.state().date, '1903-04-20');
});

test('a renamed mission still loads through its alias', () => {
  const save = makeSave(runCampaign(content(), { stopAfter: 'C1_04' }));
  for (const e of save.journal) if (e.data.mission === 'C1_04') e.data.mission = 'C1_4X';
  reseal(save);
  const raw = JSON.parse(JSON.stringify(readRaw()));
  raw.world.aliases.missions.C1_4X = 'C1_04';
  const r = loadSave(indexContent(raw), save);
  assert.equal(r.world.status('C1_04'), 'complete');
});

test('the golden slice save from version 1 still loads and means the same thing', () => {
  const r = loadSave(content(), fs.readFileSync(GOLDEN, 'utf8'), { schemas });
  assert.equal(r.ok, true, r.message);
  const w = r.world;
  assert.equal(w.flag('c1_01.wage_packets'), 'kept');
  assert.equal(w.resolve('mercy.strongbox').id, 'packets_name_up');
  assert.equal(w.value('warrants.count'), 1);
  assert.equal(w.value('fund.balance'), 121);
  assert.equal(w.knows('player', 'bc1891.amos_barred_exit'), true);
  assert.deepEqual(r.physical.entities['horse.amos'].coat, 'bay');
  assert.deepEqual(r.warnings, []);
});
