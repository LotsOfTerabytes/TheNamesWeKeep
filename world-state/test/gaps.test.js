'use strict';
// Content 0.1.2: abandoning companion missions, the C4_05 and C5_04 freezes, the slate, the track plan,
// the left-behind piles and the 1910 objects that move to Lark Siding.
const test = require('node:test');
const assert = require('node:assert/strict');
const { content, runCampaign, PROFILES } = require('./helpers');

test('a companion mission can be abandoned and is offered again; a required one cannot', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'C3_01' });
  const before = w.journal.length;
  w.startMission('A_ROSA_1');
  w.reachStage('route');
  assert.deepEqual(w.abandonMission(), { abandoned: 'A_ROSA_1' });
  assert.equal(w.state().active, null);
  assert.ok(w.journal.length <= before + 1, 'only the start date may remain');
  assert.ok(w.available().includes('A_ROSA_1'));
  w.startMission('C3_02');
  assert.throws(() => w.abandonMission(), /required/);
});

test('C4_05 freezes how much is provable, C5_04 its injuries and belongings, in every profile', () => {
  for (const [name, prof] of Object.entries(PROFILES)) {
    const w = runCampaign(content(), { ...prof, stopAfter: 'C5_04' });
    assert.ok(['core', 'corroborated', 'comprehensive'].includes(w.flag('c4_05.provable')), name);
    assert.ok(['few', 'some', 'many'].includes(w.flag('c5_04.injuries')), name);
    assert.ok(['few', 'some', 'most'].includes(w.flag('c5_04.belongings')), name);
  }
});

test('the slate shows rationing after C4_01 and the track plan goes up after C4_02', () => {
  const w = runCampaign(content(), { stopAfter: 'C4_02' });
  w.enterZone('mercy');
  assert.equal(w.resolve('mercy.slate').id, 'rationing');
  assert.equal(w.resolve('mercy.reading_room.track_plan').id, 'pinned');
});

test('goods the wagons could not take are left in Mercy after C5_02', () => {
  const w = runCampaign(content(), { stopAfter: 'C5_02', choices: { 'c5_02.cargo': ['tools'] } });
  w.enterZone('mercy');
  assert.equal(w.resolve('mercy.left_behind.tools').id, 'taken');
  assert.equal(w.resolve('mercy.left_behind.provisions').id, 'left');
  assert.equal(w.resolve('mercy.reading_room.track_plan').id, 'absent');
});

test('when Mercy is lost, the table and the cup are at Lark Siding in 1910', () => {
  const w = runCampaign(content(), PROFILES.careless);
  assert.equal(w.flag('c6_02.mercy_status'), 'elsewhere');
  w.enterZone('mercy');
  assert.equal(w.resolve('mercy.table.short_leg').id, 'moved_to_lark_siding');
  assert.equal(w.resolve('mercy.press.amos_cup').id, 'moved_to_lark_siding');
  w.enterZone('lark_siding');
  assert.equal(w.resolve('lark_siding.table.short_leg').id, 'wooden_shim');
  assert.equal(w.resolve('lark_siding.press.amos_cup').id, 'pencils_by_press');
});
