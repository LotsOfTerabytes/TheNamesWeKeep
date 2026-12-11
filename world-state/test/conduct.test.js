'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const { assess } = require('../src/conduct');
const { content, runCampaign } = require('./helpers');

const killing = { act: 'kill', victim: { class: 'civilian' }, zone: 'valley', witnesses: ['rosa'], identified: 'named' };

test('the rulebook ignores whether an act happened in a mission', () => {
  const c = content();
  const inMission = assess(c, { ...killing, mission: 'C1_01' });
  const freeRoam = assess(c, { ...killing, mission: null });
  assert.deepEqual(inMission, freeRoam);
});

test('the same killing in C1_01 and in free roam leaves the same record and the same debt', () => {
  const c = content();
  const a = runCampaign(c, { stopAfter: 'P02' });
  a.startMission('C1_01');
  const inMission = a.recordConduct(killing);
  const b = runCampaign(c, { stopAfter: 'C1_01' });
  const freeRoam = b.recordConduct(killing);
  assert.deepEqual(inMission.assess, freeRoam.assess);
  assert.equal(inMission.assess.severity, 4);
  assert.equal(inMission.assess.warrant, true);
  assert.equal(inMission.assess.trust.rosa, -3);
});

test('the C1_01 robbery is a crime like any other: it reaches Dane\'s board in C1_03', () => {
  const c = content();
  const w = runCampaign(c, {
    stopAfter: 'C1_03',
    during: { 'C1_01:stop_coach': x => x.recordConduct({ act: 'rob', victim: { class: 'security' }, zone: 'valley', witnesses: ['coach_guard'], identified: 'description' }) }
  });
  assert.equal(w.value('warrants.count'), 1);
  assert.equal(w.resolve('county_seat.warrant_board').id, 'mercy_descriptions');
  assert.deepEqual(w.pendingAcks(), []); // C1_01's own supper scene acknowledges it
});

test('a mission only acknowledges what its scenes were written for', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'P02' });
  w.startMission('C1_01');
  w.recordConduct({ act: 'kill', victim: { class: 'security' }, zone: 'valley', witnesses: ['bea'], identified: 'description' });
  w.chooseApproach('switchback');
  w.choose('c1_01.wage_packets', 'returned');
  w.completeMission();
  assert.equal(w.pendingAcks().length, 1); // severity 3, above C1_01's own limit of 2
  const played = w.enterZone('mercy');
  assert.deepEqual(played, ['ack.supper.refusal']);
  assert.deepEqual(w.pendingAcks(), []);
});

test('nothing serious goes unremarked: one scene, then the fallback takes the rest', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'C1_01' });
  w.recordConduct({ ...killing, witnesses: ['nell'] });
  w.recordConduct({ act: 'assault', victim: { class: 'worker' }, zone: 'valley', witnesses: [], identified: 'none' });
  assert.equal(w.pendingAcks().length, 2);
  const played = w.enterZone('mercy');
  assert.deepEqual(played, ['ack.nell.names_it', 'ack.mercy.talk']);
  assert.deepEqual(w.pendingAcks(), []);
  assert.equal(w.score('trust', 'nell'), -3);
});

test('a required mission start is also a trigger, so avoiding Mercy does not avoid it', () => {
  const w = runCampaign(content(), { stopAfter: 'C1_01' });
  w.recordConduct({ act: 'assault', victim: { class: 'civilian' }, zone: 'valley', witnesses: [], identified: 'none' });
  const { reactions } = w.startMission('C1_02');
  assert.deepEqual(reactions, ['ack.companion.remark']);
});

test('attacking a protected person fails and records nothing', () => {
  const c = content();
  const w = runCampaign(c, { stopAfter: 'C1_01' });
  const before = w.journal.length;
  assert.deepEqual(w.recordConduct({ act: 'assault', victim: { id: 'nell' }, zone: 'mercy' }), { fail: true, restart: 'lastSafe' });
  assert.equal(w.journal.length, before);
  w.startMission('C1_02');
  assert.equal(w.recordConduct({ act: 'kill', victim: { id: 'june' }, zone: 'valley' }).restart, 'checkpoint');
});

test('a restart discards everything after the checkpoint, crimes included', () => {
  const w = runCampaign(content(), { stopAfter: 'P02' });
  w.startMission('C1_01');
  w.reachStage('stop_coach');
  w.recordConduct(killing);
  assert.equal(w.state().conduct.length, 1);
  assert.equal(w.failMission('amos_incapacitated').restartAt, 'stop_coach');
  assert.equal(w.state().conduct.length, 0);
});

test('robbing a civilian in free roam lowers restitution until that person is repaid, and no further', () => {
  const w = runCampaign(content(), { stopAfter: 'C2_02' });
  const base = w.score('restitution');
  const { id } = w.recordConduct({ act: 'rob', victim: { class: 'civilian' }, zone: 'valley', witnesses: [], identified: 'none' });
  assert.equal(w.score('restitution'), base - 3);
  w.addLedger({ track: 'restitution', kind: 'stolen_property_returned', amount: 10, harm: `harm.conduct_${id}` });
  assert.equal(w.score('restitution'), base); // capped at what was taken
});

test('restitution cannot be bought with unrelated good deeds', () => {
  const w = runCampaign(content(), { stopAfter: 'C2_02' });
  assert.throws(() => w.addLedger({ track: 'restitution', kind: 'claim_funded', amount: 5, harm: 'harm.fishing' }), /active harm/);
  assert.throws(() => w.addLedger({ track: 'restitution', kind: 'donation', amount: 5, harm: 'harm.guard_injury' }), /does not count/);
  w.addLedger({ track: 'restitution', kind: 'property_returned', amount: 9, harm: 'harm.lindqvist_property' });
  assert.equal(w.score('restitution'), 6); // already repaid in C2_02; capped
});

test('readiness from hunting is capped per chapter', () => {
  const w = runCampaign(content(), { stopAfter: 'C3_03' });
  const before = w.score('readiness');
  for (let i = 0; i < 5; i++) w.addLedger({ track: 'readiness', kind: 'food_retained', amount: 1 });
  assert.equal(w.score('readiness'), before + 2);
});

test('robbing someone and paying them back never comes out ahead', () => {
  const w = runCampaign(content(), { stopAfter: 'C2_02' });
  const base = w.score('restitution');
  for (let i = 0; i < 5; i++) {
    const { id } = w.recordConduct({ act: 'rob', victim: { class: 'civilian' }, zone: 'valley', witnesses: [], identified: 'none' });
    w.addLedger({ track: 'restitution', kind: 'stolen_property_returned', amount: 3, harm: `harm.conduct_${id}` });
  }
  assert.equal(w.score('restitution'), base);
});

test('civilian harm during the payroll job turns injuries to many', () => {
  const c = content();
  const w = runCampaign(c, {
    stopAfter: 'C4_04', // C4_03 closes free roam; Mercy is next seen in C4_04
    during: { 'C4_03:workers': x => x.recordConduct({ act: 'assault', victim: { class: 'worker' }, zone: 'rail_corridor', witnesses: ['bea'], identified: 'description' }) },
    choices: {},
    approaches: { C4_02: 'armed' }
  });
  assert.equal(w.flag('c4_03.injuries'), 'many');
  assert.equal(w.resolve('mercy.reading_room.cots').id, 'cots_many');
});
