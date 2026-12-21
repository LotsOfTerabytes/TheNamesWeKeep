'use strict';

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { randomUUID } = require('node:crypto');
const { parseArgs } = require('node:util');
const { inside, readJson, runProcess } = require('./lib');
const { routeReport, shaFile } = require('./world-streaming');
const { worldStreaming: valley } = require('../../Build/CI/Pipeline.json');

function verifiedFile(root, record) {
  const filename = inside(root, record.path);
  const stat = fs.lstatSync(filename);
  if (!stat.isFile() || stat.size <= 0 || stat.size !== record.bytes ||
      fs.realpathSync.native(filename).toLowerCase() !== filename.toLowerCase() ||
      shaFile(filename) !== record.sha256) {
    throw new Error(`Seed artifact differs from its manifest: ${record.path}`);
  }
  return filename;
}

function seedInputs(manifestFile) {
  const seed = readJson(manifestFile);
  if (seed.schemaVersion !== 1 || seed.artifactKind !== 'pso-seed' ||
      seed.purpose !== 'pso-recording-seed' || seed.status !== 'seed-only' ||
      seed.configuration !== 'Development' || seed.shaderFormat !== 'PCD3D_SM5' ||
      !seed.features?.includes(valley.feature) || !seed.maps?.includes(valley.map) ||
      !seed.artifacts?.executable || seed.gameExecutable !== seed.artifacts.executable.path ||
      !seed.engine?.version || !Number.isSafeInteger(seed.engine.changelist) || !Array.isArray(seed.stableKeyEvidence) ||
      !seed.buildId || !seed.sourceFingerprint) {
    throw new Error('A verified Win64 Development recording seed containing Mercy Valley is required.');
  }
  const root = path.dirname(manifestFile);
  const executable = verifiedFile(root, seed.artifacts.executable);
  const keys = seed.stableKeyEvidence.filter(record => record.role === 'stable-keys');
  if (!keys.some(record => record.library === 'Global') ||
      !keys.some(record => record.library === 'TheNamesWeKeep')) {
    throw new Error('The seed must retain the same cook’s Global and game shader keys.');
  }
  const keyFiles = keys.map(record =>
    verifiedFile(inside(root, 'Evidence/CookedMetadata'), { ...record, path: record.evidence }));
  return { executable, keyFiles, seed, manifestSha256: shaFile(manifestFile) };
}

function recordingEvidence(log, label) {
  const enabled = log.split(/\r?\n/).some(line =>
    line.includes(`LogTNWKPSORecording: Display: state=enabled route=${label} `) &&
    line.includes(' rhi=D3D12 shader_format=PCD3D_SM5 '));
  const matches = log.split(/\r?\n/).filter(line =>
    line.includes(`LogTNWKPSORecording: Display: state=artifact_verified route=${label} map=${valley.map} `));
  const match = matches.length === 1 && / cache=Saved\/CollectedPSOs\/([^\\/\r\n]+\.rec\.upipelinecache) parsed_psos=(\d+) route_completion=unverified$/.exec(matches[0]);
  const pipelineCount = match && Number(match[2]);
  if (!enabled || !match || !Number.isSafeInteger(pipelineCount) || pipelineCount <= 0) {
    throw new Error(`${label}: no unique verified native DX12 SM5 PSO recording in the runtime log.`);
  }
  return { filename: match[1], pipelineCount };
}

function capture(manifestFile, output) {
  if (process.platform !== 'win32') throw new Error('Packaged DX12 SM5 capture requires Windows.');
  const { executable, seed, manifestSha256 } = seedInputs(manifestFile);
  let directoryToCheck = path.resolve(os.tmpdir());
  while (true) {
    if (fs.lstatSync(directoryToCheck).isSymbolicLink()) {
      throw new Error('The Windows temporary directory must resolve without redirection.');
    }
    const parent = path.dirname(directoryToCheck);
    if (parent === directoryToCheck) break;
    directoryToCheck = parent;
  }
  const temp = fs.realpathSync.native(os.tmpdir());
  fs.mkdirSync(output);
  const recordings = [];
  for (const route of valley.routes) {
    const label = `MercyValley${route.id}`;
    const directory = path.join(output, route.id);
    fs.mkdirSync(directory);
    const profile = path.join(temp, `TNWK-PSO-${randomUUID().replaceAll('-', '')}`);
    fs.mkdirSync(profile);
    const runtimeLog = path.join(directory, 'runtime.log');
    const routeFile = path.join(directory, 'route.json');
    const processFile = path.join(directory, 'process.log');
    runProcess(executable, [valley.map, '-d3d12', '-sm5', '-tnwkrecordpso', '-psocache', '-logPSO',
      `-tnwkpsoroute=${label}`, `-TNWKValleyRoute=${route.id}`,
      `-TNWKStreamingRange=${valley.streamingProfile}`, '-TNWKValleyRouteExit',
      '-windowed', '-ResX=1920', '-ResY=1080', '-unattended', '-nosound', '-nosplash',
      `-UserDir=${profile}`, `-abslog=${runtimeLog}`, `-TNWKValleyRouteReport=${routeFile}`],
    { name: label, cwd: path.dirname(executable), log: processFile, timeoutSeconds: valley.routeTimeoutSeconds });
    const completion = routeReport(readJson(routeFile), route, valley);
    const { filename, pipelineCount } = recordingEvidence(fs.readFileSync(runtimeLog, 'utf8'), label);
    const collected = path.join(profile, 'Saved/CollectedPSOs');
    const nativeCache = inside(collected, filename);
    const raw = fs.lstatSync(nativeCache);
    if (!raw.isFile() || raw.size <= 57) throw new Error(`${label}: native recording is absent or empty.`);
    const destination = path.join(directory, filename);
    fs.copyFileSync(nativeCache, destination, fs.constants.COPYFILE_EXCL);
    const cacheSha256 = shaFile(destination);
    if (cacheSha256 !== shaFile(nativeCache)) throw new Error(`${label}: copied recording hash differs.`);
    recordings.push({
      label, completion, pipelineCount, cache: `${route.id}/${filename}`, cacheSha256,
      routeSha256: shaFile(routeFile), runtimeLogSha256: shaFile(runtimeLog), processLogSha256: shaFile(processFile),
    });
  }
  if (shaFile(manifestFile) !== manifestSha256 || shaFile(executable) !== seed.artifacts.executable.sha256) {
    throw new Error('Seed identity changed during the route captures.');
  }
  const report = {
    schemaVersion: 1, purpose: 'valley-pso-recording-diagnostics', seedManifestSha256: manifestSha256,
    sourceFingerprint: seed.sourceFingerprint, seedBuildId: seed.buildId, engine: seed.engine,
    executableSha256: seed.artifacts.executable.sha256, recordings,
  };
  fs.writeFileSync(path.join(output, 'valley-recording-manifest.json'), JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
}

if (require.main === module) {
  try {
    const { values } = parseArgs({ options: { seed: { type: 'string' }, output: { type: 'string' } } });
    if (!values.seed || !values.output) throw new Error('Supply --seed <pso-seed-manifest.json> and --output <new directory>.');
    capture(path.resolve(values.seed), path.resolve(values.output));
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}

module.exports = { seedInputs, recordingEvidence };
