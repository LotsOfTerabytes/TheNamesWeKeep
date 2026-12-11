'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const { content, runCampaign, PROFILES } = require('./helpers');

function upToC1_01Choice(value) {
  const w = runCampaign(content(), { stopAfter: 'P02' });
  w.startMission('C1_01');
  w.enterZone('valley');
  w.chooseApproach('switchback');
  w.choose('c1_01.wage_packets', value);
  w.completeMission();
  return w;
}

test('the strongbox changes on the next arrival in Mercy, not in front of the player', () => {
  const w = upToC1_01Choice('kept');
  assert.equal(w.resolve('mercy.strongbox').id, 'bare');
  w.enterZone('mercy');
  assert.equal(w.resolve('mercy.strongbox').id, 'packets_name_up');
  assert.equal(w.resolve('mercy.fund_jar').id, 'full');
});

test('scene dressing follows the choice at once: the C1_01 supper', () => {
  assert.equal(upToC1_01Choice('returned').resolve('mercy.supper.c1_01_menu').id, 'beans');
  assert.equal(upToC1_01Choice('kept').resolve('mercy.supper.c1_01_menu').id, 'meat_and_coffee');
});

test('returning the wages leaves the jar lower than keeping them', () => {
  const kept = upToC1_01Choice('kept'); kept.enterZone('mercy');
  const back = upToC1_01Choice('returned'); back.enterZone('mercy');
  assert.equal(kept.resolve('mercy.fund_jar').id, 'full');
  assert.equal(back.resolve('mercy.fund_jar').id, 'half');
});

test('a lent wagon is missing from the yard until the Prices bring it back', () => {
  const c = content();
  const lent = runCampaign(c, { stopAfter: 'C1_02' });
  assert.equal(lent.resolve('mercy.yard.wagon_2').id, 'absent_lent');
  assert.equal(runCampaign(c, { stopAfter: 'C2_03' }).resolve('mercy.yard.wagon_2').id, 'present');
  const kept = runCampaign(c, { stopAfter: 'C1_02', choices: { 'c1_02.wagon_lent': false } });
  assert.equal(kept.resolve('mercy.yard.wagon_2').id, 'present');
});

test('the returned stove is in use the next time Amos passes the Lindqvist claim', () => {
  const w = runCampaign(content(), { stopAfter: 'C2_01' });
  w.enterZone('lindqvist_claim');
  assert.equal(w.resolve('lindqvist.stove').id, 'absent');
  const after = runCampaign(content(), { stopAfter: 'C2_02' });
  assert.equal(after.resolve('lindqvist.stove').id, 'absent'); // last seen before the return
  after.enterZone('lindqvist_claim');
  assert.equal(after.resolve('lindqvist.stove').id, 'in_use_smoking');
});

test('the empty chair: Nell eats apart when trust is low', () => {
  const c = content();
  assert.equal(runCampaign(c, { ...PROFILES.careless, stopAfter: 'C2_05' }).resolve('mercy.supper.seat_nell').id, 'eats_apart');
  assert.equal(runCampaign(c, { stopAfter: 'C2_05' }).resolve('mercy.supper.seat_nell').id, 'own_place');
  assert.equal(runCampaign(c, { stopAfter: 'C2_04' }).resolve('mercy.supper.seat_nell').id, 'beside_amos');
});

test('Mercy in 1910 is the bible\'s three endings, decided at C6_02', () => {
  const c = content();
  const got = Object.fromEntries(Object.entries(PROFILES).map(([k, p]) => [k, runCampaign(c, p).resolve('mercy.layer').id]));
  assert.deepEqual(got, { generous: '1910_cooperative', middling: '1910_lease', careless: '1910_abandoned' });
});

test('the card under the leg becomes a wooden shim only in 1910', () => {
  const c = content();
  assert.equal(runCampaign(c, { stopAfter: 'P01' }).resolve('mercy.table.short_leg').id, 'folded_card');
  assert.equal(runCampaign(c, { stopAfter: 'C6_05' }).resolve('mercy.table.short_leg').id, 'folded_card');
  assert.equal(runCampaign(c, { stopAfter: 'E01' }).resolve('mercy.table.short_leg').id, 'wooden_shim');
});

test('every object resolves to one of its own variants at every step of every profile', () => {
  const c = content();
  for (const p of Object.values(PROFILES)) {
    const w = runCampaign(c, p);
    for (const o of c.objects.values()) assert.ok(o.variants.includes(w.resolve(o.id)), o.id);
  }
});
