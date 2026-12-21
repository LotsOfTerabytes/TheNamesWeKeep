'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const { auditStoryShipping } = require('../audit-story-shipping');

function sample() {
  const binary = Buffer.alloc(512);
  binary.write('MZ', 0);
  binary.writeUInt32LE(128, 60);
  binary.writeUInt32LE(0x4550, 128);
  binary.writeUInt32LE(0xcafebabe, 136);
  return {
    binary,
    linkMap: ' TheNamesWeKeep-Win64-Shipping\r\n Timestamp is cafebabe\r\n ?GetStoryView@UTNWKStorySubsystem@@',
    ufs: 'TheNamesWeKeep/Content/Maps/L_Bootstrap.umap\t2026-12-13\r\n',
    nonUfs: 'TheNamesWeKeep/Binaries/Win64/TheNamesWeKeep-Win64-Shipping.exe\t2026-12-13\r\n',
    looseFiles: [],
  };
}

test('recognizes a Shipping package with read-only story-state symbols', () => {
  const result = auditStoryShipping(sample());
  assert.equal(result.passed, true);
  assert.deepEqual(result.mapPaths, ['TheNamesWeKeep/Content/Maps/L_Bootstrap.umap']);
});

test('detects debug symbols, UTF-16 registration strings, and staged debug data', () => {
  const input = sample();
  input.binary.write('tnwk.Story.Picker', 180, 'utf16le');
  input.linkMap += '\r\n ?SelectOutcome@UTNWKStorySubsystem@@\r\n ?TogglePicker@ATNWKMercyPreviewController@@';
  input.ufs += 'TheNamesWeKeep/Content/World/Debug/L_MercyYardPreview.umap\t2026-12-13\r\n';
  input.looseFiles = ['TheNamesWeKeep\\world-state\\exports\\beat-snapshots.json'];
  const result = auditStoryShipping(input);
  assert.equal(result.passed, false);
  assert.equal(result.findings.length, 5);
});

test('refuses a mismatched binary, an incomplete stage, and missing story symbols', () => {
  const input = sample();
  assert.throws(() => auditStoryShipping({ ...input, linkMap: input.linkMap.replace('cafebabe', '003311bb') }), /matching Shipping/);
  assert.throws(() => auditStoryShipping({ ...input, nonUfs: '' }), /staging manifests/);
  assert.throws(() => auditStoryShipping({ ...input, linkMap: input.linkMap.replace('GetStoryView', 'RandomMethod') }), /read-only story-state/i);
});
