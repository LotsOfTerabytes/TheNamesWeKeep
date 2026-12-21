'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { createHash } = require('node:crypto');
const { Blocked, files, inside, readJson } = require('./lib');

const digest = bytes => createHash('sha256').update(bytes).digest('hex');

function iniEntries(filename) {
  let section = '';
  const entries = [];
  for (const raw of fs.readFileSync(filename, 'utf8').replace(/^\uFEFF/, '').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || /^[;#]/.test(line)) continue;
    const heading = /^\[([^\]]+)\]$/.exec(line);
    if (heading) { section = heading[1].trim().toLowerCase(); continue; }
    const pair = /^([^=]+)=(.*)$/.exec(line);
    if (pair) entries.push({ section, key: pair[1].trim().toLowerCase(), value: pair[2].split(';')[0].trim().replace(/^"(.*)"$/, '$1') });
  }
  return entries;
}

function seedShaderPolicy(root) {
  const engineFile = inside(root, 'Config/DefaultEngine.ini');
  const gameFile = inside(root, 'Config/DefaultGame.ini');
  if (!fs.existsSync(engineFile) || !fs.existsSync(gameFile)) throw new Blocked('PsoSeedGate requires ENG-owned DefaultEngine.ini and DefaultGame.ini pins before Gate.');
  const engine = iniEntries(engineFile);
  const game = iniEntries(gameFile);
  const aliases = new Set(['needsshaderstablekeys', 'bneedsshaderstablekeys']);
  const stable = engine.filter(item => item.section === 'devoptions.shaders' && aliases.has(item.key));
  const shared = game.filter(item => item.section === '/script/unrealed.projectpackagingsettings' && item.key === 'bsharematerialshadercode');
  const defaultStable = stable.filter(item => item.key === 'bneedsshaderstablekeys').at(-1) ?? stable.filter(item => item.key === 'needsshaderstablekeys').at(-1);
  if (!defaultStable || defaultStable.value.toLowerCase() !== 'true' || !shared.length || shared.at(-1).value.toLowerCase() !== 'true') throw new Blocked('Before PsoSeedGate, engine-platform must explicitly pin effective NeedsShaderStableKeys/bNeedsShaderStableKeys=True and bShareMaterialShaderCode=True. The newer bNeedsShaderStableKeys alias takes precedence.');
  const checkedFiles = [engineFile, gameFile];
  const windowsEngine = [...engine];
  const windowsGame = [...game];
  for (const filename of files(path.join(root, 'Config'))) {
    const relative = path.relative(root, filename).replace(/\\/g, '/');
    if (!/^Config\/Windows(?:Editor)?\/.*(?:Engine|Game)\.ini$/i.test(relative)) continue;
    checkedFiles.push(filename);
    if (/\/Windows\//i.test(relative)) (filename.toLowerCase().endsWith('engine.ini') ? windowsEngine : windowsGame).push(...iniEntries(filename));
  }
  const effective = (entries, section, key) => entries.filter(item => item.section === section && item.key === key).at(-1)?.value.toLowerCase();
  const stableEffective = effective(windowsEngine, 'devoptions.shaders', 'bneedsshaderstablekeys') ?? effective(windowsEngine, 'devoptions.shaders', 'needsshaderstablekeys');
  if (stableEffective !== 'true' || effective(windowsGame, '/script/unrealed.projectpackagingsettings', 'bsharematerialshadercode') !== 'true') throw new Blocked('The effective Windows shader-stable-key/shared-code setting is disabled by a project override.');
  const targetSection = '/script/windowstargetplatform.windowstargetsettings';
  const defaultFormats = engine.filter(item => item.section === targetSection && item.key.replace(/^[+.!-]/, '') === 'd3d12targetedshaderformats');
  if (!defaultFormats.some(item => item.key === '!d3d12targetedshaderformats' && item.value.toLowerCase() === 'cleararray')) throw new Blocked('The bounded seed requires an explicitly cleared project D3D12 targeted-format list.');
  let targetFormats = [];
  for (const item of windowsEngine.filter(item => item.section === targetSection && item.key.replace(/^[+.!-]/, '') === 'd3d12targetedshaderformats')) {
    if (item.key.startsWith('!')) targetFormats = [];
    else if (item.key.startsWith('-')) targetFormats = targetFormats.filter(value => value !== item.value);
    else if (item.key.startsWith('+') || item.key.startsWith('.')) targetFormats.push(item.value);
    else targetFormats = [item.value];
  }
  if (new Set(targetFormats).size !== 1 || targetFormats[0] !== 'PCD3D_SM5') throw new Blocked('The effective Windows seed shader-format list must contain only PCD3D_SM5.');
  const policy = {
    schemaVersion: 1, shaderFormat: 'PCD3D_SM5', needsShaderStableKeys: true, shareMaterialShaderCode: true,
    effectiveWindowsSettings: { needsShaderStableKeys: stableEffective, shareMaterialShaderCode: 'true', d3d12TargetedShaderFormats: [...new Set(targetFormats)] },
    configFiles: checkedFiles.map(filename => ({ path: path.relative(root, filename).replace(/\\/g, '/'), sha256: digest(fs.readFileSync(filename)) })),
    runtimeConfigOverrides: [
      '-ini:Engine:[DevOptions.Shaders]:NeedsShaderStableKeys=True',
      '-ini:Engine:[DevOptions.Shaders]:bNeedsShaderStableKeys=True',
      '-ini:Game:[/Script/UnrealEd.ProjectPackagingSettings]:bShareMaterialShaderCode=True',
    ],
  };
  policy.fingerprint = digest(JSON.stringify(policy));
  return policy;
}

function rejectBundledCaches(root) {
  const caches = ['Content', 'Plugins'].flatMap(relative => files(path.join(root, relative))).filter(filename => /\.upipelinecache$/i.test(filename));
  if (caches.length) throw new Blocked(`PSO seed refuses bundled .upipelinecache inputs; quarantine/review them outside cook inputs first: ${caches.map(filename => path.relative(root, filename)).join(', ')}`);
}

function requireSeedGate(gate, sourceFingerprint, policy) {
  if (gate.mode !== 'gate' || gate.status !== 'passed' || gate.sourceFingerprint !== sourceFingerprint || gate.psoSeedPolicy?.fingerprint !== policy.fingerprint) throw new Blocked('PsoSeedPackage requires a passing --mode gate --for-pso-seed report for these exact inputs and pre-Gate shader pins.');
}

function shkHeader(bytes) {
  if (bytes.length < 24 || bytes.readBigUInt64LE(0) !== 0x524448534c425453n || bytes.readInt32LE(8) !== 2) throw new Error('Stable shader key file is truncated or has an unsupported STBLSHDR header/version.');
  const count = bytes.readBigInt64LE(12);
  const hashes = bytes.readInt32LE(20);
  if (count <= 0n || count > BigInt(bytes.length) || hashes <= 0 || 24 + hashes * 20 >= bytes.length) throw new Error('Stable shader key file has empty or impossible entry/hash counts.');
  return { keyCount: Number(count), hashCount: hashes, formatVersion: 2 };
}

function freshRecord(metadataRoot, filename, window) {
  const realRoot = fs.realpathSync.native(metadataRoot);
  if (!fs.existsSync(filename) || fs.lstatSync(filename).isSymbolicLink()) throw new Error(`Required same-cook metadata is absent or a link: ${filename}`);
  const actual = fs.realpathSync.native(filename);
  const relative = path.relative(realRoot, actual);
  const stat = fs.statSync(actual);
  if (!relative || relative.startsWith('..') || path.isAbsolute(relative) || !stat.isFile() || stat.size <= 0 || stat.mtimeMs < window.startedMs - 2000 || stat.mtimeMs > window.finishedMs + 2000) throw new Error(`Cook metadata escapes its fresh root, is empty or is stale: ${filename}`);
  const bytes = fs.readFileSync(actual);
  return { relative: relative.replace(/\\/g, '/'), source: actual, bytes: bytes.length, sha256: digest(bytes), modifiedAt: stat.mtime.toISOString() };
}

function snapshotCookMetadata(cookedDirectory, projectLibrary, window) {
  if (!Number.isFinite(window.startedMs) || !Number.isFinite(window.finishedMs) || window.finishedMs < window.startedMs) throw new Error('Invalid cook time window.');
  const metadataRoot = path.join(cookedDirectory, projectLibrary, 'Metadata');
  if (!fs.existsSync(metadataRoot)) throw new Blocked('The fresh cook did not produce the expected project Metadata directory.');
  const records = [];
  const stableNames = files(path.join(metadataRoot, 'PipelineCaches')).filter(filename => /^ShaderStableInfo-.+-PCD3D_SM5\.shk$/.test(path.basename(filename)));
  for (const filename of stableNames) {
    const library = /^ShaderStableInfo-(.+)-PCD3D_SM5\.shk$/.exec(path.basename(filename))[1];
    const record = freshRecord(metadataRoot, filename, window);
    records.push({ ...record, role: 'stable-keys', library, ...shkHeader(fs.readFileSync(filename)) });
  }
  for (const required of [projectLibrary, 'Global']) if (!records.some(record => record.role === 'stable-keys' && record.library === required)) throw new Blocked(`The fresh cook emitted no ${required} PCD3D_SM5 stable-key library; no empty substitute is generated.`);
  for (const relative of ['CookMetadata.ucookmeta', 'DevelopmentAssetRegistry.bin', 'CookedIniVersion.txt', 'CookedSettings.txt']) records.push({ ...freshRecord(metadataRoot, path.join(metadataRoot, relative), window), role: 'cook-metadata' });
  for (const filename of files(path.join(metadataRoot, 'ShaderLibrarySource'))) {
    const record = freshRecord(metadataRoot, filename, window);
    if (filename.endsWith('.json')) readJson(filename);
    records.push({ ...record, role: 'shader-library-metadata' });
  }
  return { metadataRoot, records };
}

function authenticateSeedMetadata(snapshot, native, enginePin, projectLibrary) {
  if (native.schemaVersion !== 1 || native.purpose !== 'pso-seed-shader-validation' || native.status !== 'passed' || native.platform !== 'Windows' || native.shaderFormat !== 'PCD3D_SM5' || native.projectLibrary !== projectLibrary || native.engineVersion !== enginePin.version || native.engineChangelist !== enginePin.changelist || native.assetRegistryHashMatched !== true || !Array.isArray(native.stableKeys) || native.stableKeys.length !== snapshot.records.filter(item => item.role === 'stable-keys').length || native.failures?.length) throw new Error('Native stable-key/cook metadata authentication did not pass for this pinned seed.');
  if (path.resolve(native.metadataDirectory) !== path.resolve(snapshot.metadataRoot)) throw new Error('Native validation belongs to another cook metadata directory.');
  for (const record of snapshot.records) {
    if (digest(fs.readFileSync(record.source)) !== record.sha256) throw new Error(`Metadata changed during native verification: ${record.relative}`);
    if (record.role === 'stable-keys') {
      const match = native.stableKeys.find(item => item.library === record.library && path.resolve(item.file) === path.resolve(record.source));
      if (!match || path.resolve(match.file) !== path.resolve(record.source) || match.keyCount !== record.keyCount || match.wrongFormatCount !== 0) throw new Error(`Native stable-key payload/format/count mismatch: ${record.library}`);
    }
  }
  return true;
}

function copySeedEvidence(snapshot, destination) {
  if (fs.existsSync(destination)) throw new Error('Seed metadata evidence destination already exists; never replace prior evidence.');
  fs.mkdirSync(destination, { recursive: true });
  return snapshot.records.map(record => {
    const target = inside(destination, record.relative);
    fs.mkdirSync(path.dirname(target), { recursive: true });
    fs.copyFileSync(record.source, target, fs.constants.COPYFILE_EXCL);
    if (digest(fs.readFileSync(record.source)) !== record.sha256 || digest(fs.readFileSync(target)) !== record.sha256) throw new Error(`Seed metadata copy hash differs: ${record.relative}`);
    const { source, ...metadata } = record;
    return { ...metadata, evidence: path.relative(destination, target).replace(/\\/g, '/') };
  });
}

function snapshotSeedLogs(logDirectory, capturedStream, window) {
  const names = files(logDirectory);
  if (!names.some(filename => /^Log(?:_\d+)?\.txt$/i.test(path.basename(filename))) ||
      !names.some(filename => /^Cook-.+\.txt$/i.test(path.basename(filename)))) throw new Error('The isolated UAT directory must retain both the full AutomationTool log and its copied Cook commandlet log.');
  const records = names.map(filename => {
    const record = freshRecord(logDirectory, filename, window);
    return { ...record, relative: `UAT/${record.relative}`, role: 'full-uat-cook-log' };
  });
  records.push({ ...freshRecord(path.dirname(capturedStream), capturedStream, window), relative: 'CapturedUAT.log', role: 'captured-uat-output' });
  return { records };
}

function rejectSeedArtifact(manifest, consumer) {
  if (manifest.artifactKind === 'pso-seed' || manifest.purpose === 'pso-recording-seed') throw new Blocked(`PSO seed artifacts cannot satisfy ${consumer}.`);
}

module.exports = { seedShaderPolicy, rejectBundledCaches, requireSeedGate, shkHeader, snapshotCookMetadata, authenticateSeedMetadata, copySeedEvidence, snapshotSeedLogs, rejectSeedArtifact };
