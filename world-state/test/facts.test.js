'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const { World } = require('../src/world');
const { content, runCampaign, PROFILES } = require('./helpers');

test('1891 facts are true from the first frame, and the player does not know them yet', () => {
  const w = World.newGame(content());
  assert.equal(w.facts().get('bc1891.amos_barred_exit'), true);
  assert.equal(w.knows('amos', 'bc1891.amos_barred_exit'), true);
  assert.equal(w.knows('player', 'bc1891.amos_barred_exit'), false);
  assert.equal(w.facts().has('nell.surname'), false);
});

test('after P02 the player knows what Amos did and Nell does not', () => {
  const w = runCampaign(content(), { stopAfter: 'P02' });
  assert.equal(w.knows('player', 'bc1891.amos_barred_exit'), true);
  assert.equal(w.knows('nell', 'bc1891.amos_barred_exit'), false);
  assert.equal(w.knows('nell', 'bc1891.amos_rescued_nell'), true);
});

test('after C2_05 Nell knows, and her surname is Duarte', () => {
  const w = runCampaign(content(), { stopAfter: 'C2_05' });
  assert.equal(w.knows('nell', 'bc1891.amos_knew_ada_inside'), true);
  assert.equal(w.facts().get('nell.surname'), 'Duarte');
  assert.equal(w.knows('rosa', 'bc1891.amos_barred_exit'), false);
});

test('after C4_05 the account is public', () => {
  const w = runCampaign(content(), { stopAfter: 'C4_05' });
  assert.equal(w.knows('rosa', 'bc1891.amos_barred_exit'), true);
  assert.equal(w.knows('dane', 'bc1891.amos_held_position'), true);
});

test('opposite choices across the whole campaign produce identical facts', () => {
  const c = content();
  const a = runCampaign(c, PROFILES.generous);
  const b = runCampaign(c, PROFILES.careless);
  assert.deepEqual([...a.facts()].sort(), [...b.facts()].sort());
  assert.notDeepEqual([...a.state().flags].sort(), [...b.state().flags].sort());
  assert.equal(a.facts().get('amos.executed'), true);
  assert.equal(b.facts().get('nell.final_issue'), true);
});

test('there is no way to set a fact', () => {
  const w = World.newGame(content());
  assert.equal(typeof w.setFact, 'undefined');
  assert.throws(() => w._append('FactSet', { fact: 'nell.surname', value: 'Rook' }), /unknown event type/);
});

test('choices are irreversible and belong to their mission', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'P02' });
  assert.throws(() => w.choose('c1_01.wage_packets', 'kept'), /not running/);
  w.startMission('C1_01');
  w.choose('c1_01.wage_packets', 'kept');
  assert.throws(() => w.choose('c1_01.wage_packets', 'returned'), /irreversible/);
  assert.throws(() => w.choose('c1_02.farewell', 'honoured'), /not running/);
});

test('a mission cannot complete with an allocation left unmade', () => {
  const w = runCampaign(content(), { stopAfter: 'P02' });
  w.startMission('C1_01');
  assert.throws(() => w.completeMission(), /c1_01.wage_packets/);
});
