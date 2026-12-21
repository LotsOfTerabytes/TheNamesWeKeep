'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { inside, readJson, runProcess } = require('./lib');
const { seedInputs, recordingEvidence } = require('./pso-valley-capture');
const { routeReport, shaFile } = require('./world-streaming');
const { project, worldStreaming: valley } = require('../../Build/CI/Pipeline.json');

function recordingInputs(filename, seedInput) {
  const report = readJson(filename);
  const { seed, manifestSha256 } = seedInput;
  if (report.schemaVersion !== 1 || report.purpose !== 'valley-pso-recording-diagnostics' ||
      report.seedManifestSha256 !== manifestSha256 || report.seedBuildId !== seed.buildId ||
      report.sourceFingerprint !== seed.sourceFingerprint || report.executableSha256 !== seed.artifacts.executable.sha256 ||
      !Array.isArray(report.recordings) || report.recordings.length !== valley.routes.length) {
    throw new Error('The capture manifest does not belong to this recording seed.');
  }
  const root = path.dirname(filename);
  return valley.routes.map(route => {
    const label = `MercyValley${route.id}`;
    const entry = report.recordings.find(record => record.label === label);
    if (!entry) throw new Error(`Capture is missing ${label}.`);
    const runtimeLog = path.join(root, route.id, 'runtime.log');
    const routeFile = path.join(root, route.id, 'route.json');
    if (shaFile(runtimeLog) !== entry.runtimeLogSha256 || shaFile(routeFile) !== entry.routeSha256 ||
        shaFile(path.join(root, route.id, 'process.log')) !== entry.processLogSha256) {
      throw new Error(`Capture evidence bytes changed for ${label}.`);
    }
    routeReport(readJson(routeFile), route, valley);
    const verified = recordingEvidence(fs.readFileSync(runtimeLog, 'utf8'), label);
    if (entry.cache !== `${route.id}/${verified.filename}` || entry.pipelineCount !== verified.pipelineCount) {
      throw new Error(`Native log and capture manifest disagree for ${label}.`);
    }
    const cache = inside(root, entry.cache);
    if (shaFile(cache) !== entry.cacheSha256) throw new Error(`Native cache bytes changed for ${label}.`);
    return cache;
  });
}

function stableCount(log) {
  const loaded = /Loaded (\d+) stable PSOs from .*\. (\d+) PSOs rejected,/g;
  const written = /Wrote (\d+) binary PSOs \(graphics:/g;
  const input = [...log.matchAll(loaded)];
  const output = [...log.matchAll(written)];
  const count = output.length === 1 && Number(output[0][1]);
  if (input.length !== 1 || Number(input[0][2]) !== 0 ||
      !Number.isSafeInteger(count) || count <= 0 || Number(input[0][1]) !== count) {
    throw new Error('Unreal did not report a complete, nonempty stable-cache conversion.');
  }
  return count;
}

function build(seedFile, captureFile, engine, projectFile, output) {
  const seedInput = seedInputs(seedFile);
  const captureManifestSha256 = shaFile(captureFile);
  const version = readJson(path.join(engine, 'Engine/Build/Build.version'));
  if ([version.MajorVersion, version.MinorVersion, version.PatchVersion].join('.') !== seedInput.seed.engine.version ||
      version.Changelist !== seedInput.seed.engine.changelist) {
    throw new Error('The converter must use the same Unreal version and changelist as the recording seed.');
  }
  const recordings = recordingInputs(captureFile, seedInput);
  const editor = path.join(engine, 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe');
  if (path.basename(projectFile) !== project || !fs.statSync(projectFile).isFile()) {
    throw new Error(`Supply the compiled integration project ${project}.`);
  }
  fs.mkdirSync(output);
  const intermediate = path.join(output, 'MercyValley-PCD3D_SM5.spc');
  const cache = path.join(output, 'MercyValley-PCD3D_SM5.stable.upipelinecache');
  const common = [projectFile, '-run=ShaderPipelineCacheTools', '-nullrhi', '-unattended', '-nop4'];
  const convert = (command, inputs) => {
    const runtimeLog = path.join(output, `${command}.log`);
    runProcess(editor, [...common, command, ...inputs, `-abslog=${runtimeLog}`], {
      name: command, cwd: path.dirname(projectFile), log: path.join(output, `${command}.process.log`), timeoutSeconds: 240,
    });
    return runtimeLog;
  };
  const expandLog = convert('Expand', [...recordings, ...seedInput.keyFiles, intermediate]);
  if (fs.statSync(intermediate).size <= 0) throw new Error('Unreal did not produce a stable-key intermediate.');
  const buildLog = convert('Build', [intermediate, ...seedInput.keyFiles, cache]);
  const pipelineCount = stableCount(fs.readFileSync(buildLog, 'utf8'));
  if (fs.statSync(cache).size <= 57) throw new Error('The resulting pipeline cache is empty.');
  if (captureManifestSha256 !== shaFile(captureFile) || seedInput.manifestSha256 !== shaFile(seedFile)) {
    throw new Error('Capture or seed identity changed during conversion.');
  }
  fs.writeFileSync(path.join(output, 'valley-cache-diagnostic.json'), JSON.stringify({
    schemaVersion: 1, purpose: 'valley-pso-cache-diagnostics', seedManifestSha256: seedInput.manifestSha256,
    captureManifestSha256, pipelineCount, cache: path.basename(cache), sha256: shaFile(cache),
    intermediateSha256: shaFile(intermediate), expandLogSha256: shaFile(expandLog), buildLogSha256: shaFile(buildLog),
  }, null, 2) + '\n', { flag: 'wx' });
}

if (require.main === module) {
  try {
    const { values } = parseArgs({ options: {
      seed: { type: 'string' }, capture: { type: 'string' }, 'engine-root': { type: 'string' },
      project: { type: 'string' }, output: { type: 'string' },
    } });
    const paths = [values.seed, values.capture, values['engine-root'], values.project, values.output];
    if (paths.some(value => !value)) throw new Error('Supply --seed, --capture, --engine-root, --project and --output.');
    build(...paths.map(value => path.resolve(value)));
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}

module.exports = { recordingInputs, stableCount };
