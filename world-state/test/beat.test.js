'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const test = require('node:test');
const { checkCampaign, indexContent } = require('../src/content');
const { World } = require('../src/world');
const { content, freshRaw, PROFILES, runCampaign } = require('./helpers');
const { OUTPUT, YARD_FIXTURE, buildExport, render } = require('../tools/export-beats');

const c = content();
const exported = buildExport(c);
const yardObjects = ['mercy.table.short_leg', 'mercy.reading_room.bea_peg', 'mercy.fund_jar'];
const yardVariants = snapshot => yardObjects.map(id => snapshot.objects[id].variant);

test('required beats advance by phase and companion activity keeps the latest required beat', () => {
  const w = World.newGame(c);
  assert.equal(w.beat(), null);
  w.startMission('P01');
  assert.deepEqual(w.beat(), { mission: 'P01', phase: 'Running', ordinal: 0 });
  const completed = runCampaign(c, { stopAfter: 'P01' });
  assert.deepEqual(completed.beat(), { mission: 'P01', phase: 'After', ordinal: 1 });
  completed.startMission('P02');
  assert.deepEqual(completed.beat(), { mission: 'P02', phase: 'Running', ordinal: 2 });

  let companionStarted = false;
  runCampaign(c, { ...PROFILES.generous, afterStart(world, id) {
    if (world.c.missions.get(id).required) return;
    companionStarted = true;
    assert.equal(world.beat().phase, 'After');
    assert.ok(world.c.missions.get(world.beat().mission).required);
    assert.equal(world.state().active, id);
  } });
  assert.ok(companionStarted);
});

test('export enumerates all 216 canonical snapshots and all current objects', () => {
  const required = c.missionList.filter(m => m.required);
  assert.deepEqual(Object.keys(exported.campaigns), Object.keys(PROFILES));
  for (const snapshots of Object.values(exported.campaigns)) {
    assert.equal(snapshots.length, 72);
    snapshots.forEach((snapshot, ordinal) => {
      assert.deepEqual(snapshot.beat, { mission: required[ordinal >> 1].id,
        phase: ordinal % 2 === 0 ? 'Running' : 'After', ordinal });
      assert.deepEqual(Object.keys(snapshot.objects), [...c.objects.keys()]);
    });
  }
});

test('named yard fixture reproduces the QA variants without changing canonical history', () => {
  const first = exported.campaigns.careless[1];
  assert.equal(first.date, '1903-04-18');
  assert.deepEqual(yardVariants(first), ['folded_card', 'empty', 'half']);
  const canonical = Object.values(exported.campaigns).map(snapshots =>
    snapshots.find(x => x.beat.mission === 'C4_04' && x.beat.phase === 'Running'));
  assert.deepEqual(canonical.map(x => x.objects['mercy.fund_jar'].variant), ['full', 'full', 'half']);
  const fixture = exported.fixtures[YARD_FIXTURE];
  assert.equal(fixture.date, '1903-09-02');
  assert.deepEqual(fixture.beat, canonical[2].beat);
  assert.deepEqual(fixture.facts, canonical[2].facts);
  assert.deepEqual(fixture.outcomes, canonical[2].outcomes);
  assert.equal(fixture.values['fund.balance'], 36);
  assert.deepEqual(yardVariants(fixture), ['folded_card', 'bea_hat', 'low']);
});

test('all seven advertised override snapshots reproduce their value via Node replay', () => {
  assert.equal(exported.overrides.length, 7);
  for (const { id, value, snapshot } of exported.overrides) {
    assert.deepEqual(snapshot.outcomes[id], value);
  }
});

test('export handles double the current object catalogue and matches the checked-in fixture', () => {
  const raw = freshRaw();
  raw.objects.objects.push(...raw.objects.objects.map(object => ({ ...object, id: `qa.${object.id}` })));
  const indexed = indexContent(raw);
  assert.deepEqual(checkCampaign(indexed), []);
  const expanded = buildExport(indexed);
  assert.equal(Object.keys(expanded.campaigns.generous[0].objects).length, 2 * c.objects.size);
  assert.equal(Object.keys(expanded.fixtures[YARD_FIXTURE].objects).length, 2 * c.objects.size);
  assert.equal(fs.readFileSync(OUTPUT, 'utf8').replace(/\r\n/g, '\n'), render(c));
});
