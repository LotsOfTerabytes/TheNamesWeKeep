'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { createHash } = require('node:crypto');
const {
  Blocked, inside, canonicalText, validateLintPolicy, findTempChains,
  requireStableCache, verifyReference, validateAutomationReport, selectChangedPackages, runProcess, junit,
} = require('../ci/lib');

function sandbox(t) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'tnwk-ci-test-'));
  t.after(() => {
    const resolved = path.resolve(root);
    assert.equal(path.dirname(resolved), path.resolve(os.tmpdir()));
    assert.ok(path.basename(resolved).startsWith('tnwk-ci-test-'));
    fs.rmSync(resolved, { recursive: true, force: true });
  });
  return root;
}

const rules = { schemaVersion: 1, rules: [{ id: 'BlueprintGlue', owner: 'engine-platform', backend: 'TNWKBlueprintGlue', status: 'active', fix: 'Keep Blueprint as thin glue.' }] };
const noExceptions = { schemaVersion: 1, exceptions: [] };
const exception = { rule: 'BlueprintGlue', owner: 'engine-platform', asset: '/Game/Maps/Test', reason: 'Seeded unit-test fixture only.', approvedBy: 'fixture-owner', createdOn: '2026-12-01', expiresOn: '2026-12-14' };

test('lint policy accepts owned narrow exceptions within fourteen days', () => {
  assert.equal(validateLintPolicy(rules, { schemaVersion: 1, exceptions: [exception] }, new Date('2026-12-11')).active.length, 1);
});

for (const [name, alteration] of [
  ['expired', { expiresOn: '2026-12-10' }],
  ['too long', { expiresOn: '2026-12-20' }],
  ['unowned', { owner: 'different-department' }],
  ['wildcard', { asset: '/Game/*' }],
  ['future', { createdOn: '2026-12-12' }],
  ['invalid date', { createdOn: '2026-02-31' }],
  ['expiry boundary', { expiresOn: '2026-12-11' }],
  ['empty package segment', { asset: '/Game//Test' }],
  ['missing approver', { approvedBy: '   ' }],
]) {
  test(`lint policy rejects an ${name} exception`, () => {
    assert.throws(() => validateLintPolicy(rules, { schemaVersion: 1, exceptions: [{ ...exception, ...alteration }] }, new Date('2026-12-11')));
  });
}

test('TEMP content and fact ownership cannot be waived even with approval metadata', () => {
  for (const rule of ['TempAssets', 'FactOwnership']) {
    const catalogue = { schemaVersion: 1, rules: [{ id: rule, owner: 'tools-pipeline', backend: 'TNWKLint', status: 'active', fix: 'Restore the project invariant.' }] };
    assert.throws(() => validateLintPolicy(catalogue, { schemaVersion: 1, exceptions: [{ ...exception, rule, owner: 'tools-pipeline' }] }, new Date('2026-12-11')), /cannot be waived/);
  }
});

test('inactive rules name their waiting story and never become passes', () => {
  const document = { schemaVersion: 1, rules: [{ id: 'MeshLods', owner: 'world-streaming', status: 'inactive', waitingFor: 'US-WLD-01', fix: 'Author LODs.' }] };
  const result = validateLintPolicy(document, noExceptions);
  assert.equal(result.active.length, 0);
  assert.equal(result.inactive.length, 1);
  assert.throws(() => validateLintPolicy({ schemaVersion: 1, rules: [{ ...document.rules[0], waitingFor: undefined }] }, noExceptions));
});

test('duplicate rules and exceptions are rejected', () => {
  assert.throws(() => validateLintPolicy({ schemaVersion: 1, rules: [...rules.rules, ...rules.rules] }, noExceptions));
  assert.throws(() => validateLintPolicy(rules, { schemaVersion: 1, exceptions: [exception, exception] }, new Date('2026-12-11')));
});

test('temporary assets are detected two references deep, with a chain', () => {
  const graph = { '/Game/Root': ['/Game/Middle'], '/Game/Middle': ['/Game/TEMP_Chair'], '/Game/TEMP_Chair': [] };
  assert.deepEqual(findTempChains(graph, ['/Game/Root']), [['/Game/Root', '/Game/Middle', '/Game/TEMP_Chair']]);
});

test('temporary-asset graph traversal terminates at cycles and ignores unreachable assets', () => {
  const graph = { '/Game/Root': ['/Game/Middle'], '/Game/Middle': ['/Game/Root'], '/Game/TEMP_Unreachable': [] };
  assert.deepEqual(findTempChains(graph, ['/Game/Root']), []);
});

test('asset-only changes produce a deduplicated exact package manifest', () => {
  assert.deepEqual(selectChangedPackages(['Content/Props/Chair.uasset', 'Content/Props/Chair.uexp', 'Content/Maps/Fixture.umap', 'docs/note.md']), {
    mode: 'changed', packages: ['/Game/Maps/Fixture', '/Game/Props/Chair'], reasons: [],
  });
});

test('source, rule, preset and plugin changes require all-assets lint', () => {
  for (const filename of ['Source/TNWKLint/Private/Rule.cpp', 'Build/Lint/Rules.json', 'Config/DefaultEngine.ini', 'Plugins/Plugin/Content/Asset.uasset', 'TheNamesWeKeep.uproject']) assert.equal(selectChangedPackages([filename]).mode, 'all');
});

test('changed manifests reject traversal paths and never guess unsupported asset names', () => {
  assert.throws(() => selectChangedPackages(['../Content/Asset.uasset']));
  assert.throws(() => selectChangedPackages(['Content/../Content/Asset.uasset']));
  assert.equal(selectChangedPackages(['Content/Props/Chair With Space.uasset']).mode, 'all');
});

test('source paths cannot escape the checkout', () => {
  assert.throws(() => inside(process.cwd(), '../outside'));
  assert.throws(() => inside(process.cwd(), path.resolve('/outside')));
  assert.throws(() => inside(process.cwd(), 'D:outside'));
  assert.throws(() => inside(process.cwd(), '\\\\server\\outside'));
  assert.equal(inside(process.cwd(), 'Build/CI/Pipeline.json'), path.resolve('Build/CI/Pipeline.json'));
});

test('generated-text comparison normalizes CRLF only and catches substantive drift', () => {
  assert.equal(canonicalText(Buffer.from('a\r\nb\r\n')), canonicalText(Buffer.from('a\nb\n')));
  assert.notEqual(canonicalText(Buffer.from('a\r\nb\r\n')), canonicalText(Buffer.from('a\nb changed\n')));
  assert.notEqual(canonicalText(Buffer.from('a \n')), canonicalText(Buffer.from('a\n')));
  assert.notEqual(canonicalText(Buffer.from('a\rb')), canonicalText(Buffer.from('a\nb')));
});

const pin = { version: '5.8.4', changelist: 58902052 };
function cacheFixture(root) {
  const cache = Buffer.alloc(80);
  cache.writeBigUInt64LE(0x5049504543414348n, 0);
  cache.writeBigUInt64LE(49n, 33);
  cache.writeBigUInt64LE(0x544F435354415232n, 49);
  fs.writeFileSync(path.join(root, 'fixture.upipelinecache'), cache);
  fs.writeFileSync(path.join(root, 'recording.log'), 'Synthetic unit-test data, not performance or cache-recording evidence.');
  const manifest = { schemaVersion: 1, engineVersion: pin.version, engineChangelist: pin.changelist, platform: 'PCD3D_SM5', recordedBuildId: 'unit-test-only', routes: ['fixture-route'], materialMisses: [], sourceRecordings: [{ routeId: 'fixture-route', buildId: 'unit-test-only', pipelineCount: 1, log: 'recording.log' }], cache: 'fixture.upipelinecache', sha256: createHash('sha256').update(cache).digest('hex') };
  fs.writeFileSync(path.join(root, 'manifest.json'), JSON.stringify(manifest));
  return manifest;
}

test('missing recorded PSO manifest blocks Package rather than creating a cache', t => {
  const root = sandbox(t);
  assert.throws(() => requireStableCache(root, 'missing.json', pin), Blocked);
  assert.deepEqual(fs.readdirSync(root), []);
});

test('a stable-cache manifest requires matching bytes, pin and recording evidence', t => {
  const root = sandbox(t);
  const manifest = cacheFixture(root);
  assert.equal(requireStableCache(root, 'manifest.json', pin).bytes, 80);
  manifest.engineVersion = '5.9.0';
  fs.writeFileSync(path.join(root, 'manifest.json'), JSON.stringify(manifest));
  assert.throws(() => requireStableCache(root, 'manifest.json', pin), /does not match/);
});

test('empty, corrupt, out-of-bounds or hash-mismatched cache bytes fail', t => {
  const root = sandbox(t);
  for (const mutation of [bytes => bytes.subarray(0, 0), bytes => { bytes[0] = 0; return bytes; }, bytes => { bytes.writeBigUInt64LE(1000n, 33); return bytes; }]) {
    const manifest = cacheFixture(root);
    const changed = mutation(fs.readFileSync(path.join(root, manifest.cache)));
    fs.writeFileSync(path.join(root, manifest.cache), changed);
    manifest.sha256 = createHash('sha256').update(changed).digest('hex');
    fs.writeFileSync(path.join(root, 'manifest.json'), JSON.stringify(manifest));
    assert.throws(() => requireStableCache(root, 'manifest.json', pin));
  }
  const manifest = cacheFixture(root);
  manifest.sha256 = '0'.repeat(64);
  fs.writeFileSync(path.join(root, 'manifest.json'), JSON.stringify(manifest));
  assert.throws(() => requireStableCache(root, 'manifest.json', pin));
});

test('recordings with zero pipelines or missing logs cannot support Package', t => {
  const root = sandbox(t);
  const manifest = cacheFixture(root);
  manifest.sourceRecordings[0].pipelineCount = 0;
  fs.writeFileSync(path.join(root, 'manifest.json'), JSON.stringify(manifest));
  assert.throws(() => requireStableCache(root, 'manifest.json', pin), /positive pipeline count/);
});

const expectedMachine = { model: 'Latitude 5540', processorContains: 'i7-1370P', adapterContains: 'Iris(R) Xe', driverVersion: '32.0.101.7077', requireMains: true };
const goodMachine = { model: 'Latitude 5540', processor: 'Intel Core i7-1370P', adapter: 'Intel(R) Iris(R) Xe Graphics', driverVersion: '32.0.101.7077', mains: true };
test('only the pinned laptop on mains passes the machine preflight', () => {
  assert.equal(verifyReference(goodMachine, expectedMachine), true);
  for (const altered of [{ ...goodMachine, mains: false }, { ...goodMachine, driverVersion: 'newer-unbaselined' }, { ...goodMachine, model: 'Desktop' }]) assert.throws(() => verifyReference(altered, expectedMachine), /wrong machine/);
});

test('automation must execute actual tests and export success evidence', t => {
  const root = sandbox(t);
  const filename = path.join(root, 'index.json');
  assert.throws(() => validateAutomationReport(filename), /did not export/);
  for (const result of [{ succeeded: 0, tests: [] }, { succeeded: 1, failed: 1, tests: [{ state: 'Success' }] }, { succeeded: 1, notRun: 1, tests: [{ state: 'Success' }] }, { succeeded: 1, tests: [{ state: 'InProcess' }] }]) {
    fs.writeFileSync(filename, JSON.stringify(result));
    assert.throws(() => validateAutomationReport(filename));
  }
  fs.writeFileSync(filename, JSON.stringify({ succeeded: 1, failed: 0, notRun: 0, tests: [{ state: 'Success' }] }));
  assert.equal(validateAutomationReport(filename).succeeded, 1);
});

test('Unreal UTF-8 BOM automation reports are accepted without hiding failed tests', t => {
  const root = sandbox(t);
  const filename = path.join(root, 'index.json');
  const report = { succeeded: 1, succeededWithWarnings: 0, failed: 0, notRun: 0, inProcess: 0, tests: [{ state: 'Success', errors: 0 }] };
  fs.writeFileSync(filename, '\uFEFF' + JSON.stringify(report, null, 2).replace(/\n/g, '\r\n'));
  assert.equal(validateAutomationReport(filename).succeeded, 1);
  report.failed = 1;
  fs.writeFileSync(filename, '\uFEFF' + JSON.stringify(report));
  assert.throws(() => validateAutomationReport(filename), /failures/);
});

test('process errors and nonzero exits preserve named logs and fail', t => {
  const root = sandbox(t);
  const log = path.join(root, 'failing.log');
  assert.throws(() => runProcess(process.execPath, ['-e', 'console.log("seeded failure"); process.exit(3)'], { name: 'seeded', cwd: root, log, timeoutSeconds: 5 }), /failed/);
  assert.match(fs.readFileSync(log, 'utf8'), /seeded failure/);
});

test('JUnit distinguishes failure, blocked work and inactive dependencies', () => {
  const report = { mode: 'gate', steps: [{ id: 'error<&', status: 'failed', reason: 'bad <asset>' }, { id: 'cache', status: 'blocked', reason: 'not recorded' }], pending: [{ id: 'parity', reason: 'waiting for US-NAR-02' }] };
  const output = junit(report);
  assert.match(output, /failures="1" skipped="2"/);
  assert.match(output, /error&lt;&amp;/);
  assert.match(output, /<skipped message="not recorded"/);
});
