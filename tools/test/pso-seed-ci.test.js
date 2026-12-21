'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');
const {
  seedShaderPolicy,
  rejectBundledCaches,
  requireSeedGate,
  rejectSeedArtifact,
  shkHeader,
} = require('../ci/pso-seed');
const { confirmStagedCache, fingerprint } = require('../ci/lib');
const { seedInputs, recordingEvidence } = require('../ci/pso-valley-capture');
const { stableCount } = require('../ci/pso-valley-cache');
const { shaFile } = require('../ci/world-streaming');
const { worldStreaming: valley } = require('../../Build/CI/Pipeline.json');

function createProject(t) {
  const root = fs.realpathSync.native(fs.mkdtempSync(path.join(os.tmpdir(), 'tnwk-seed-ci-')));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  fs.mkdirSync(path.join(root, 'Config'));
  fs.writeFileSync(path.join(root, 'Config/DefaultEngine.ini'), [
    '[DevOptions.Shaders]',
    'bNeedsShaderStableKeys=True',
    '[/Script/WindowsTargetPlatform.WindowsTargetSettings]',
    '!D3D12TargetedShaderFormats=ClearArray',
    '+D3D12TargetedShaderFormats=PCD3D_SM5',
    '',
  ].join('\n'));
  fs.writeFileSync(path.join(root, 'Config/DefaultGame.ini'),
    '[/Script/UnrealEd.ProjectPackagingSettings]\nbShareMaterialShaderCode=True\n');
  return root;
}

test('PSO seed requires matching source and policy from a passing seed Gate', t => {
  const policy = seedShaderPolicy(createProject(t));
  const gate = { mode: 'gate', status: 'passed', sourceFingerprint: 'source', psoSeedPolicy: policy };
  assert.doesNotThrow(() => requireSeedGate(gate, 'source', policy));
  assert.throws(() => requireSeedGate({}, 'source', policy), /requires a passing/);
  assert.throws(() => requireSeedGate(gate, 'different-source', policy), /exact inputs/);
  assert.throws(() => requireSeedGate(gate, 'source', { fingerprint: 'different-policy' }), /pre-Gate shader pins/);
});

test('PSO seed rejects effective shader overrides and pre-existing bundled caches', t => {
  const root = createProject(t);
  const windowsConfig = path.join(root, 'Config/Windows');
  fs.mkdirSync(windowsConfig);
  fs.writeFileSync(path.join(windowsConfig, 'WindowsEngine.ini'),
    '[DevOptions.Shaders]\nbNeedsShaderStableKeys=False\n');
  assert.throws(() => seedShaderPolicy(root), /disabled by a project override/);
  assert.doesNotThrow(() => rejectBundledCaches(root));
  const directory = path.join(root, 'Content/PipelineCaches/Windows');
  fs.mkdirSync(directory, { recursive: true });
  fs.writeFileSync(path.join(directory, 'stale.stable.upipelinecache'), 'fixture');
  assert.throws(() => rejectBundledCaches(root), /refuses bundled/);
});

test('normal packaging and qualification consumers reject either seed identity marker', () => {
  for (const consumer of ['Package', 'Nightly', 'WorldStreamingChecks']) {
    assert.throws(() => rejectSeedArtifact({ artifactKind: 'pso-seed' }, consumer), /cannot satisfy/);
    assert.throws(() => rejectSeedArtifact({ purpose: 'pso-recording-seed' }, consumer), /cannot satisfy/);
    assert.doesNotThrow(() => rejectSeedArtifact({ artifactKind: 'package' }, consumer));
  }
});

test('stable-key header requires a supported version and plausible nonzero counts', () => {
  const bytes = Buffer.alloc(96);
  bytes.writeBigUInt64LE(0x524448534c425453n, 0);
  bytes.writeInt32LE(2, 8);
  bytes.writeBigInt64LE(3n, 12);
  bytes.writeInt32LE(1, 20);
  assert.deepEqual(shkHeader(bytes), { keyCount: 3, hashCount: 1, formatVersion: 2 });
  assert.throws(() => shkHeader(bytes.subarray(0, 23)), /truncated/);
  bytes.writeBigInt64LE(0n, 12);
  assert.throws(() => shkHeader(bytes), /empty or impossible/);
});

test('cook-generated Windows file order logs do not change the source fingerprint', t => {
  const root = createProject(t);
  const before = fingerprint(root);
  const openOrder = path.join(root, 'Build/Windows/FileOpenOrder');
  fs.mkdirSync(openOrder, { recursive: true });
  fs.writeFileSync(path.join(openOrder, 'CookerOpenOrder.log'), 'cook output');
  fs.writeFileSync(path.join(openOrder, 'EditorOpenOrder.log'), 'editor output');
  assert.equal(fingerprint(root), before);
  fs.writeFileSync(path.join(openOrder, 'GameOpenOrder.log'), 'authored input');
  assert.notEqual(fingerprint(root), before);
});

test('valley capture requires a recording seed and detects changed artifact bytes', t => {
  const root = createProject(t);
  fs.mkdirSync(path.join(root, 'Evidence/CookedMetadata'), { recursive: true });
  const executable = path.join(root, 'TheNamesWeKeep.exe');
  fs.writeFileSync(executable, 'fixture game');
  const libraries = ['Global', 'TheNamesWeKeep'].map(library => {
    const evidence = library + '.shk';
    const filename = path.join(root, 'Evidence/CookedMetadata', evidence);
    fs.writeFileSync(filename, 'fixture keys');
    return { role: 'stable-keys', library, evidence, bytes: 12, sha256: shaFile(filename) };
  });
  const file = path.join(root, 'pso-seed-manifest.json');
  const manifest = {
    schemaVersion: 1, artifactKind: 'pso-seed', purpose: 'pso-recording-seed', status: 'seed-only',
    configuration: 'Development', shaderFormat: 'PCD3D_SM5', maps: [valley.map], features: [valley.feature],
    gameExecutable: 'TheNamesWeKeep.exe', buildId: 'fixture', sourceFingerprint: 'fixture-fingerprint',
    engine: { version: '5.8.4', changelist: 58902052 },
    artifacts: { executable: { path: 'TheNamesWeKeep.exe', bytes: 12, sha256: shaFile(executable) } },
    stableKeyEvidence: libraries,
  };
  fs.writeFileSync(file, JSON.stringify({ ...manifest, maps: [] }));
  assert.throws(() => seedInputs(file), /containing Mercy Valley/);
  fs.writeFileSync(file, JSON.stringify(manifest));
  assert.equal(seedInputs(file).executable, executable);
  fs.writeFileSync(path.join(root, 'Evidence/CookedMetadata/Global.shk'), 'changed keys');
  assert.throws(() => seedInputs(file), /differs from its manifest/);
});

test('a valley capture log must prove the correct runtime, map, route and native save', () => {
  const label = 'MercyValleyStraight';
  const enabled = `LogTNWKPSORecording: Display: state=enabled route=${label} rhi=D3D12 shader_format=PCD3D_SM5 shader_count=4`;
  const saved = `LogTNWKPSORecording: Display: state=artifact_verified route=${label} map=${valley.map} cache=Saved/CollectedPSOs/Test.rec.upipelinecache parsed_psos=3 route_completion=unverified`;
  assert.deepEqual(recordingEvidence(enabled + '\n' + saved, label),
    { filename: 'Test.rec.upipelinecache', pipelineCount: 3 });
  assert.throws(() => recordingEvidence(saved, label), /no unique verified/);
  assert.throws(() => recordingEvidence(enabled + '\n' + saved + '\n' + saved, label), /no unique verified/);
  assert.throws(() => recordingEvidence(enabled + '\n' + saved.replace('parsed_psos=3', 'parsed_psos=0'), label), /no unique verified/);
});

test('stable cache conversion requires a native count with no rejected PSOs', () => {
  const loaded = 'Loaded 40 stable PSOs from MercyValley.spc. 0 PSOs rejected, 315 PSOs merged';
  const written = 'Wrote 40 binary PSOs (graphics: 39 compute: 1 RT: 0)';
  assert.equal(stableCount(loaded + '\n' + written), 40);
  assert.throws(() => stableCount(written), /complete, nonempty/);
  assert.throws(() => stableCount(loaded.replace('0 PSOs rejected', '1 PSOs rejected') + '\n' + written), /complete, nonempty/);
  assert.throws(() => stableCount(loaded + '\n' + written.replace('Wrote 40', 'Wrote 39')), /complete, nonempty/);
});

test('normal package requires the exact engine runtime cache entry in archived UFS', t => {
  const root = createProject(t);
  const manifest = path.join(root, 'Manifest_UFSFiles_Win64.txt');
  const expected = 'TheNamesWeKeep/Content/PipelineCaches/Windows/TheNamesWeKeep_PCD3D_SM5.stable.upipelinecache';
  fs.writeFileSync(manifest, expected.replace('/Windows/', '/Win64/') + '\t2026-12-12\r\n');
  assert.throws(() => confirmStagedCache(manifest, expected), /missing the engine’s bundled PSO path/);
  fs.writeFileSync(manifest, '\uFEFF' + expected.replaceAll('/', '\\') + '\t2026-12-12\r\n');
  assert.equal(confirmStagedCache(manifest, expected), shaFile(manifest));
});
