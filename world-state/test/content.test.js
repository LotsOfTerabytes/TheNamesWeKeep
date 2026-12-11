'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const { content, freshRaw, errorsFor } = require('./helpers');

const BIBLE_IDS = ['P01', 'P02', ...[1, 2, 3, 4, 5, 6].flatMap(ch => [1, 2, 3, 4, 5].map(n => `C${ch}_0${n}`)), 'E01', 'E02', 'E03', 'E04'];

test('content validates against the schemas and every campaign rule', () => {
  const c = content();
  assert.ok(c);
});

test('the 36 required missions are exactly the story bible\'s missions', () => {
  const c = content();
  assert.deepEqual(c.missionList.filter(m => m.required).map(m => m.id).sort(), [...BIBLE_IDS].sort());
});

test('every minimum persistent story fact is set by a required mission', () => {
  const c = content();
  for (const r of c.raw.facts.minimumPersistent) {
    const id = r.fact || r.knowledge.fact;
    assert.ok(c.facts.has(id), r.requirement);
  }
});

test('a fact claimed by two missions is caught', () => {
  const raw = freshRaw();
  raw.missions.missions.find(m => m.id === 'C2_04').establishes.push('nell.surname');
  assert.ok(errorsFor(raw).some(e => e.includes("establishes 'nell.surname'")));
});

test('a calendar where the July visit could come before the settlement is caught', () => {
  const raw = freshRaw();
  const m = raw.missions.missions.find(x => x.id === 'C6_03');
  m.prerequisites = ['C6_01']; // C6_02 no longer has to come first
  const errs = errorsFor(raw);
  assert.ok(errs.some(e => e.includes('C6_04 jumps to 1904-07-14, past C6_02')), errs.join('\n'));
});

test('a window that cannot be reached after its prerequisites is caught', () => {
  const raw = freshRaw();
  raw.missions.missions.find(x => x.id === 'C1_05').window = { earliest: '1903-05-01', latest: '1903-05-04' };
  assert.ok(errorsFor(raw).some(e => e.includes('mission C1_05: cannot start before')));
});

test('an object with no default variant is caught', () => {
  const raw = freshRaw();
  const o = raw.objects.objects.find(x => x.id === 'mercy.strongbox');
  o.variants[o.variants.length - 1].when = { fact: 'bea.died' };
  assert.ok(errorsFor(raw).some(e => e.includes('object mercy.strongbox: the last variant is the default')));
});

test('a condition waiting for a value a flag can never take is caught', () => {
  const raw = freshRaw();
  raw.objects.objects.find(x => x.id === 'mercy.strongbox').variants[0].when = { flag: 'c1_01.wage_packets', eq: 'spent' };
  assert.ok(errorsFor(raw).some(e => e.includes("can never be \"spent\"")));
});

test('restitution that names no real harm is caught', () => {
  const raw = freshRaw();
  raw.missions.missions.find(x => x.id === 'C2_02').effects[0].ledger[0].harm = 'harm.fishing';
  assert.ok(errorsFor(raw).some(e => e.includes('restitution must name a declared harm')));
});

test('removing the Mercy fallback reaction is caught', () => {
  const raw = freshRaw();
  raw.reactions.reactions = raw.reactions.reactions.filter(r => r.id !== 'ack.mercy.talk');
  assert.ok(errorsFor(raw).some(e => e.includes("'zone:mercy' needs a fallback")));
});
