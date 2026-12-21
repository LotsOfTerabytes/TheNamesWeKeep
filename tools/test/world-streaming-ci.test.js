'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { Blocked } = require('../ci/lib');
const { featureMaps, toggleReport, compareToggleReports, routeReport, packagedWorldRun } = require('../ci/world-streaming');
const config = require('../../Build/CI/Pipeline.json').worldStreaming;

function sandbox(t) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'tnwk-world-ci-test-'));
  t.after(() => {
    assert.equal(path.dirname(path.resolve(root)), path.resolve(os.tmpdir()));
    assert.ok(path.basename(root).startsWith('tnwk-world-ci-test-'));
    fs.rmSync(root, { recursive: true, force: true });
  });
  return root;
}

function toggleFixture() {
  return { formatVersion: 1, passed: true, map: config.map, layer: config.dataLayer, failure: '', transitions: Array.from({ length: 100 }, (_, index) => ({ activated: index % 2 === 0, actors: index % 2 === 0 ? ['crate_01', 'crate_02', 'crate_03'] : [] })) };
}

function routeFixture(route = config.routes[0]) {
  const samples = Math.ceil(route.distanceMeters / config.sampleSpacingMeters) + 1;
  return { schemaVersion: 1, route: route.id, status: 'completed', reason: '', expectedDistanceMeters: route.distanceMeters, distanceMeters: route.distanceMeters, commandedSpeedMetersPerSecond: 20, streamingRangeMeters: 256, preparationSeconds: 0.5, elapsedRouteSeconds: route.distanceMeters / 20, floorSamples: samples, missingFloorSamples: 0, detailArrivalSamples: samples, missingDetailArrivalSamples: 0, detailArrivalRadiusMeters: 150, worstGameFrameMs: 40, scope: 'development-diagnostics' };
}

test('valley cook feature is opt-in and never guesses missing assets', t => {
  const root = sandbox(t);
  assert.deepEqual(featureMaps(root, ['/Game/Maps/Base'], false, config), { maps: ['/Game/Maps/Base'], features: [] });
  assert.throws(() => featureMaps(root, ['/Game/Maps/Base'], true, config), Blocked);
  for (const relative of config.requiredAssets) {
    const filename = path.join(root, relative);
    fs.mkdirSync(path.dirname(filename), { recursive: true });
    fs.writeFileSync(filename, 'Synthetic unit-test asset availability marker; never cooked.');
  }
  assert.deepEqual(featureMaps(root, ['/Game/Maps/Base'], true, config), { maps: ['/Game/Maps/Base', config.map], features: [config.feature] });
});

test('unfetched LFS map pointers block valley cook', t => {
  const root = sandbox(t);
  for (const relative of config.requiredAssets) {
    const filename = path.join(root, relative);
    fs.mkdirSync(path.dirname(filename), { recursive: true });
    fs.writeFileSync(filename, 'version https://git-lfs.github.com/spec/v1\noid sha256:unit-test\n');
  }
  assert.throws(() => featureMaps(root, [], true, config), /not been fetched/);
});

test('one hundred settled editor-game transitions compare exactly with packaged identities', () => {
  const baseline = toggleFixture();
  assert.equal(toggleReport(baseline, config).transitionCount, 100);
  assert.equal(compareToggleReports(baseline, structuredClone(baseline), config).comparedTransitions, 100);
});

test('a passing process cannot hide a failed or incomplete toggle report', () => {
  for (const alteration of [{ passed: false }, { transitions: [] }, { map: '/Game/WrongMap' }, { layer: '/Game/WrongLayer' }]) assert.throws(() => toggleReport({ ...toggleFixture(), ...alteration }, config));
});

test('toggle report rejects duplicate, unsorted, disappearing and unloaded actor identities', () => {
  for (const actors of [['crate_02', 'crate_01'], ['crate_01', 'crate_01'], []]) {
    const report = toggleFixture();
    report.transitions[0].actors = actors;
    assert.throws(() => toggleReport(report, config));
  }
  const unloaded = toggleFixture();
  unloaded.transitions[1].actors = ['crate_01'];
  assert.throws(() => toggleReport(unloaded, config));
  const changed = toggleFixture();
  changed.transitions[2].actors = ['crate_99'];
  assert.throws(() => toggleReport(changed, config));
});

test('internally stable but different packaged actors fail baseline parity', () => {
  const packaged = toggleFixture();
  for (const entry of packaged.transitions) if (entry.activated) entry.actors = ['other_01'];
  assert.throws(() => compareToggleReports(toggleFixture(), packaged, config), /differ from editor-game/);
});

test('both route contracts require distance, twenty metres per second and Lowest range', () => {
  for (const route of config.routes) assert.equal(routeReport(routeFixture(route), route, config).distanceMeters, route.distanceMeters);
  for (const alteration of [{ distanceMeters: 2999 }, { commandedSpeedMetersPerSecond: 15 }, { streamingRangeMeters: 384 }, { route: 'Curve' }]) assert.throws(() => routeReport({ ...routeFixture(), ...alteration }, config.routes[0], config));
});

test('route failure, missing probes, incomplete station coverage and invalid values fail', () => {
  for (const alteration of [{ status: 'failed' }, { missingFloorSamples: 1 }, { missingDetailArrivalSamples: 1 }, { floorSamples: 1 }, { detailArrivalSamples: 0 }, { worstGameFrameMs: NaN }, { detailArrivalRadiusMeters: 384 }, { detailArrivalRadiusMeters: undefined }]) assert.throws(() => routeReport({ ...routeFixture(), ...alteration }, config.routes[0], config));
});

test('a route ending exactly on a sampling station needs no duplicate endpoint', () => {
  const route = { id: 'Straight', distanceMeters: 3200 };
  const fixture = routeFixture(route);
  assert.equal(fixture.floorSamples, 101);
  assert.equal(routeReport(fixture, route, config).floorSamples, 101);
});

test('game-tick gaps remain diagnostics and never masquerade as a presented-frame pass', () => {
  const result = routeReport({ ...routeFixture(), worstGameFrameMs: 500 }, config.routes[0], config);
  assert.equal(result.worstGameTickGapMs, 500);
  assert.match(result.performanceAcceptance, /not evaluated/);
  assert.equal(result.p99, undefined);
});

test('world runtime requires the feature-specific Development package manifest', t => {
  const root = sandbox(t);
  const runRoot = path.join(root, 'Saved/CI/unit');
  fs.mkdirSync(runRoot, { recursive: true });
  assert.throws(() => packagedWorldRun(root, runRoot, 'fingerprint', config), Blocked);
  const executable = path.join(runRoot, 'Package/Windows/Game.exe');
  fs.mkdirSync(path.dirname(executable), { recursive: true });
  fs.writeFileSync(executable, 'Synthetic unit-test artifact marker; never executed.');
  const manifest = { schemaVersion: 1, configuration: 'Development', sourceFingerprint: 'fingerprint', maps: [config.map], features: [config.feature], gameExecutable: 'Package/Windows/Game.exe' };
  const filename = path.join(runRoot, 'package-manifest.json');
  fs.writeFileSync(filename, JSON.stringify(manifest));
  assert.equal(packagedWorldRun(root, runRoot, 'fingerprint', config).executable, executable);
  fs.writeFileSync(filename, JSON.stringify({ ...manifest, configuration: 'Shipping' }));
  assert.throws(() => packagedWorldRun(root, runRoot, 'fingerprint', config), Blocked);
  fs.writeFileSync(filename, JSON.stringify({ ...manifest, features: [] }));
  assert.throws(() => packagedWorldRun(root, runRoot, 'fingerprint', config), Blocked);
});
