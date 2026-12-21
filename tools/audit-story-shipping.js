'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { createHash } = require('node:crypto');

const BINARY = 'TheNamesWeKeep-Win64-Shipping';
const EXECUTABLE = path.join('TheNamesWeKeep', 'Binaries', 'Win64', `${BINARY}.exe`);
const MANIFESTS = ['Manifest_UFSFiles_Win64.txt', 'Manifest_NonUFSFiles_Win64.txt'];
const DEBUG_PATH = /(?:^|\/)(?:beat-snapshots\.json|L_MercyYardPreview\.umap)(?:$|[.\/])/i;
const DEBUG_SYMBOLS = [
  /FSnapshotStoryBackend/,
  /\?(?:SelectCanonical|SelectFixture|SelectOutcome|Select|Publish|RegisterCommands|OpenPicker)@UTNWKStorySubsystem@@/,
  /\?(?:ApplyBeat|FinishSwitch|RequestBeat)@ATNWKMercyPreviewGameMode@@/,
  /\?(?:TogglePicker|PickP01|PickC404|Pick)@ATNWKMercyPreviewController@@/,
  /\?(?:DrawHUD|NotifyHitBoxClick)@ATNWKMercyPreviewHUD@@/,
];
const DEBUG_TEXT = ['tnwk.Story.', 'beat-snapshots.json', 'Mercy yard story picker', 'TNWKStoryPerf'];

function stagePaths(manifest) {
  return manifest.replace(/^\uFEFF/, '').split(/\r?\n/)
    .filter(Boolean).map(line => line.split('\t')[0].replaceAll('\\', '/'));
}

function peTimestamp(binary) {
  if (binary.length < 64 || binary.toString('ascii', 0, 2) !== 'MZ') throw new Error('Expected a PE executable');
  const offset = binary.readUInt32LE(60);
  if (offset + 12 > binary.length || binary.readUInt32LE(offset) !== 0x4550) throw new Error('Invalid PE header');
  return binary.readUInt32LE(offset + 8);
}

function auditStoryShipping({ binary, linkMap, ufs, nonUfs, looseFiles }) {
  const mapHeader = linkMap.slice(0, 2048);
  const mapName = mapHeader.trimStart().split(/\s+/)[0];
  const mapTimestamp = mapHeader.match(/Timestamp is\s+([0-9a-f]+)/i);
  if (mapName !== BINARY || !mapTimestamp || Number.parseInt(mapTimestamp[1], 16) !== peTimestamp(binary)) {
    throw new Error('Expected the matching Shipping executable and linker map');
  }

  const ufsPaths = stagePaths(ufs);
  const nonUfsPaths = stagePaths(nonUfs);
  if (!ufsPaths.some(name => name.endsWith('.umap')) ||
      !nonUfsPaths.some(name => name.endsWith('/' + BINARY + '.exe'))) {
    throw new Error('Expected a cooked map and the Shipping executable in the staging manifests');
  }
  if (!linkMap.includes('?GetStoryView@UTNWKStorySubsystem@@')) {
    throw new Error('Read-only story-state linkage is missing from the symbol evidence');
  }

  const findings = [];
  for (const stagedFile of new Set([...ufsPaths, ...nonUfsPaths, ...looseFiles])) {
    if (DEBUG_PATH.test(stagedFile.replaceAll('\\', '/'))) findings.push(`Staged story debug asset: ${stagedFile}`);
  }
  for (const line of linkMap.split(/\r?\n/)) {
    if (DEBUG_SYMBOLS.some(pattern => pattern.test(line))) findings.push(`Story debug symbol: ${line.trim()}`);
  }
  for (const token of DEBUG_TEXT) {
    if (binary.includes(Buffer.from(token, 'utf8')) || binary.includes(Buffer.from(token, 'utf16le'))) {
      findings.push(`Story debug string in executable: ${token}`);
    }
  }
  return {
    passed: findings.length === 0,
    findings,
    executableSha256: createHash('sha256').update(binary).digest('hex'),
    linkMapSha256: createHash('sha256').update(linkMap).digest('hex'),
    mapPaths: ufsPaths.filter(name => name.endsWith('.umap')),
  };
}

if (require.main === module) {
  try {
    if (process.argv.length !== 4) throw new Error('Usage: node tools/audit-story-shipping.js package/Windows linker.map');
    const [, , archive, mapPath] = process.argv;
    const binary = fs.readFileSync(path.join(archive, EXECUTABLE));
    const linkMap = fs.readFileSync(mapPath, 'utf8');
    const [ufs, nonUfs] = MANIFESTS.map(name => fs.readFileSync(path.join(archive, name), 'utf8'));
    const looseFiles = fs.readdirSync(archive, { recursive: true });
    const report = auditStoryShipping({ binary, linkMap, ufs, nonUfs, looseFiles });
    console.log(JSON.stringify(report, null, 2));
    if (!report.passed) process.exitCode = 1;
  } catch (error) {
    console.error(error.message);
    process.exitCode = 2;
  }
}

module.exports = { auditStoryShipping };
