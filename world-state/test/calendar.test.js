'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const { content, runCampaign, playOne, PROFILES } = require('./helpers');

test('free roam cannot carry the date past an unfinished required mission', () => {
  const w = runCampaign(content(), { stopAfter: 'C1_01' });
  assert.equal(w.state().date, '1903-05-01');
  assert.equal(w.advanceDays(100), '1903-05-25'); // C1_02 must happen by then
  assert.equal(w.advanceDays(10), '1903-05-25');
  assert.deepEqual(w.whyNotStart('C1_02'), []);
});

test('the July 1904 visit cannot start before the testimony and the settlement', () => {
  const w = runCampaign(content(), { stopAfter: 'C5_05' });
  assert.match(w.whyNotStart('C6_05').join(), /needs C6_04, C6_02 first/);
});

test('starting a mission moves the date to its window; authored jumps move it further', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'C5_05' });
  assert.equal(w.state().date, '1904-01-18');
  assert.equal(w.chapter(), 'C6');
  const done = runCampaign(c, { stopAfter: 'C6_05' });
  assert.equal(done.state().date, '1910-08-02');
  assert.equal(done.protagonist(), 'nell');
});

test('the press-day promise is kept or broken by the date Amos turns up', () => {
  const c = content();
  assert.equal(runCampaign(c, { stopAfter: 'C1_04' }).flag('c1_04.press_promise'), 'kept');
  const late = runCampaign(c, { stopAfter: 'C1_04', before: PROFILES.careless.before });
  assert.equal(late.flag('c1_04.press_promise'), 'late');
  assert.equal(late.score('trust', 'nell'), -1);
});

test('custody closes free roam: no drifting dates, no side stories', () => {
  const w = runCampaign(content(), { stopAfter: 'C5_05' });
  assert.throws(() => w.advanceDays(1), /free roam is closed/);
  assert.match(w.whyNotStart('A_GRAVES_1').join(), /free roam is closed/);
});

test('mission time is authored: free-roam days cannot pass during a mission', () => {
  const w = runCampaign(content(), { stopAfter: 'P02' });
  w.startMission('C1_01');
  assert.throws(() => w.advanceDays(1), /running/);
});

test('companion stories expire when the continuous sequence starts, and are listed first', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'C5_03', arcs: ['A_ROSA_1'] });
  const expiring = w.expiringArcs('C5_04').map(a => a.id);
  assert.ok(expiring.includes('arc.price_house'));
  assert.ok(expiring.includes('arc.rosa_tariff')); // half done still expires
  assert.ok(!expiring.includes('arc.headstones')); // runs until E02
  playOne(w, 'C5_04');
  assert.equal(w.status('A_ROSA_2'), 'expired');
  assert.equal(w.status('A_ROSA_1'), 'complete');
  assert.match(w.whyNotStart('A_PRICE_1').join(), /expired/);
});

test('every profile completes all 36 required missions in date order', () => {
  const c = content();
  for (const p of Object.values(PROFILES)) {
    const w = runCampaign(c, p);
    const left = c.missionList.filter(m => m.required && w.status(m.id) !== 'complete').map(m => m.id);
    assert.deepEqual(left, []);
    const dates = w.journal.filter(e => e.type === 'MissionStarted').map(e => e.date);
    assert.deepEqual(dates, [...dates].sort());
  }
});
