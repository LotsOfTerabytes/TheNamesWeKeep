'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { execFileSync } = require('node:child_process');
const { randomUUID } = require('node:crypto');
const {
  Blocked, readJson, inside, files, fingerprint, canonicalText, validateLintPolicy,
  requireStableCache, confirmStagedCache, verifyReference, validateAutomationReport, selectChangedPackages, runProcess, junit,
} = require('./lib');
const { shaFile, featureMaps, toggleReport, compareToggleReports, routeReport, packagedWorldRun } = require('./world-streaming');
const { seedShaderPolicy, rejectBundledCaches, requireSeedGate, snapshotCookMetadata, authenticateSeedMetadata, copySeedEvidence, snapshotSeedLogs, rejectSeedArtifact } = require('./pso-seed');

const root = path.resolve(__dirname, '../..');

function main() {
  const { values } = parseArgs({ options: {
    mode: { type: 'string' }, 'engine-root': { type: 'string' }, 'run-id': { type: 'string' }, 'change-base': { type: 'string' }, 'with-valley': { type: 'boolean', default: false }, 'for-pso-seed': { type: 'boolean', default: false },
  }});
  const mode = values.mode;
  if (!['local', 'gate', 'package', 'pso-seed-package', 'world-streaming', 'nightly'].includes(mode)) throw new Error('Usage: node tools/ci/run.js --mode local|gate|package|pso-seed-package|world-streaming|nightly --engine-root "<UE root>" [--run-id <unique build id>] [--with-valley]');
  if (values['for-pso-seed'] && mode !== 'gate') throw new Error('--for-pso-seed is a pre-Gate invocation contract, not a Package bypass.');
  const engineRoot = values['engine-root'] ?? process.env.TNWK_ENGINE_ROOT;
  if (!engineRoot) throw new Error('Supply --engine-root or TNWK_ENGINE_ROOT. The engine pin is never guessed.');
  const runId = values['run-id'] ?? new Date().toISOString().replace(/[-:.TZ]/g, '') + `-${process.pid}`;
  if (!/^[A-Za-z0-9][A-Za-z0-9_.-]{0,119}$/.test(runId)) throw new Error('run-id must contain only ASCII letters, digits, periods, underscores and hyphens.');
  const config = readJson(path.join(root, 'Build/CI/Pipeline.json'));
  const runRoot = inside(root, `Saved/CI/${runId}`);
  fs.mkdirSync(runRoot, { recursive: true });
  const reportFile = path.join(runRoot, `${mode}.json`);
  if (fs.existsSync(reportFile)) throw new Error(`A ${mode} report already exists for this run-id; use a new ID rather than replacing evidence.`);
  const report = { schemaVersion: 1, story: 'US-TLS-02', runId, mode, startedAt: new Date().toISOString(), status: 'running', evidenceScope: 'local implementation checks; not QA acceptance or hosted branch enforcement', sourceFingerprint: fingerprint(root), steps: [], pending: config.pending };
  report.changeBase = values['change-base'] ?? null;
  const project = inside(root, config.project);
  const editor = path.join(engineRoot, 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe');

  function step(id, action) {
    const record = { id, status: 'running' };
    report.steps.push(record);
    const began = Date.now();
    console.log(`[${mode}] ${id}`);
    try {
      Object.assign(record, action() ?? {}, { status: 'passed' });
    } catch (error) {
      record.status = error instanceof Blocked ? 'blocked' : 'failed';
      record.reason = error.message;
      throw error;
    } finally {
      record.elapsedSeconds = (Date.now() - began) / 1000;
    }
    return record;
  }

  function processStep(id, exe, args, seconds = config.localTimeoutSeconds, env) {
    return step(id, () => runProcess(exe, args, { cwd: root, timeoutSeconds: seconds, log: path.join(runRoot, `${mode}.${id}.log`), name: id, env }));
  }

  function dotnetStep(id, tool, args, extraEnvironment = {}) {
    const directory = path.join(engineRoot, `Engine/Binaries/ThirdParty/DotNet/${config.bundledDotnetVersion}/win-x64`);
    const executable = path.join(directory, 'dotnet.exe');
    const assembly = path.join(engineRoot, `Engine/Binaries/DotNET/${tool}/${tool}.dll`);
    if (!fs.existsSync(executable) || !fs.existsSync(assembly)) throw new Blocked(`The pinned engine's bundled .NET or ${tool} assembly is missing; no global SDK fallback is allowed.`);
    const env = { ...process.env, ...extraEnvironment, DOTNET_ROOT: directory, DOTNET_MULTILEVEL_LOOKUP: '0', DOTNET_ROLL_FORWARD: 'LatestMajor', UE_DOTNET_VERSION: config.bundledDotnetVersion };
    const pathKey = Object.keys(env).find(key => key.toLowerCase() === 'path') ?? 'PATH';
    env[pathKey] = directory + path.delimiter + (env[pathKey] ?? '');
    return processStep(id, executable, [assembly, ...args], config.buildTimeoutSeconds, env);
  }

  function nodeStep(id, script, args = []) {
    return processStep(id, process.execPath, [path.join(root, script), ...args]);
  }

  function localChecks() {
    nodeStep('module-boundaries', 'tools/check-module-boundaries.js');
    nodeStep('engine-pin-and-patches', 'tools/check-engine-patches.js', [path.resolve(engineRoot)]);
    nodeStep('world-content', 'world-state/tools/validate.js');
    const beatExporter = 'world-state/tools/export-beats.js';
    const beatExport = 'world-state/exports/beat-snapshots.json';
    if (fs.existsSync(path.join(root, beatExporter)) || fs.existsSync(path.join(root, beatExport))) {
      nodeStep('story-snapshot-freshness', beatExporter, ['--check']);
    }
    const worldTests = files(path.join(root, 'world-state/test')).filter(name => name.endsWith('.test.js'));
    processStep('world-tests', process.execPath, ['--test', ...worldTests]);
    const toolTests = files(path.join(root, 'tools/test')).filter(name => name.endsWith('.test.js'));
    processStep('tool-tests', process.execPath, ['--test', ...toolTests]);
    step('lint-policy', () => {
      const result = validateLintPolicy(readJson(path.join(root, 'Build/Lint/Rules.json')), readJson(path.join(root, 'Build/Lint/Exceptions.json')));
      const slots = readJson(path.join(root, 'Build/CI/P01Slots.json')).slots;
      if (slots.length !== 10 || slots.some((slot, index) => slot.id !== `T${index + 1}` || typeof slot.enabled !== 'boolean' || !slot.owner || !slot.story)) throw new Error('P01 slots must name T1 through T10 in order and identify their owner and story.');
      return { activeRules: result.active.map(rule => rule.id), inactiveRules: result.inactive.map(rule => ({ id: rule.id, waitingFor: rule.waitingFor })), p01Slots: slots.map(slot => ({ ...slot, status: slot.enabled ? 'pending runner evidence' : `inactive, waiting for ${slot.story}` })) };
    });
    step('document-drift', () => {
      const temporary = path.join(runRoot, `${mode}.document-sandbox`);
      fs.mkdirSync(temporary);
      for (const relative of ['docs', 'tools', 'world-state', 'DESIGN.md', 'AGENTS.md', 'CLAUDE.md']) {
        fs.cpSync(path.join(root, relative), path.join(temporary, relative), { recursive: true, errorOnExist: true });
      }
      const differences = [];
      for (const renderer of config.documentRenderers) {
        runProcess(process.execPath, [path.join(temporary, renderer.script)], { cwd: temporary, timeoutSeconds: config.localTimeoutSeconds, log: path.join(runRoot, `${mode}.drift.${path.basename(renderer.script)}.log`), name: renderer.script });
        for (const output of renderer.outputs) {
          const existing = inside(root, output);
          const generated = inside(temporary, output);
          if (!fs.existsSync(existing) || canonicalText(fs.readFileSync(existing)) !== canonicalText(fs.readFileSync(generated))) differences.push(output);
        }
      }
      if (differences.length) throw new Error(`Generated document drift: ${differences.join(', ')}. Update the source, run its renderer, and review the result.`);
      return { rendererCount: config.documentRenderers.length, comparison: 'UTF-8 with CRLF canonicalized to LF; no other whitespace normalization', outputs: config.documentRenderers.flatMap(item => item.outputs) };
    });
  }

  function editorRun(id, args) {
    return processStep(id, editor, [project, ...args, ...(report.psoSeedPolicy?.runtimeConfigOverrides ?? []), '-unattended', '-nopause', '-nosplash', '-stdout', '-FullStdOutLogOutput'], config.automationTimeoutSeconds);
  }

  function gate() {
    if (values['for-pso-seed']) {
      step('pso-seed-pre-gate-shader-policy', () => {
        report.psoSeedPolicy = seedShaderPolicy(root);
        rejectBundledCaches(root);
        return { shaderPolicy: report.psoSeedPolicy };
      });
    }
    localChecks();
    let selection;
    const changedFile = path.join(runRoot, 'changed-packages.txt');
    step('changed-asset-selection', () => {
      const base = values['change-base'];
      if (!base) selection = { mode: 'all', packages: [], reasons: ['No provider-supplied change-base; perform a full scan.'] };
      else {
        if (!/^(?:[a-f0-9]{40}|[a-f0-9]{64})$/.test(base)) throw new Error('change-base must be the full immutable commit hash supplied by CI.');
        const git = args => execFileSync('git', args, { cwd: root, windowsHide: true, encoding: 'utf8', maxBuffer: 128 * 1024 * 1024 });
        git(['rev-parse', '--verify', `${base}^{commit}`]);
        git(['merge-base', '--is-ancestor', base, 'HEAD']);
        const changed = git(['diff', '--no-renames', '--name-only', '-z', base, '--']);
        const untracked = git(['ls-files', '--others', '--exclude-standard', '-z']);
        selection = selectChangedPackages([...new Set((changed + untracked).split('\0').filter(Boolean))]);
      }
      fs.writeFileSync(changedFile, selection.packages.join('\n') + (selection.packages.length ? '\n' : ''));
      fs.writeFileSync(path.join(runRoot, 'asset-selection.json'), JSON.stringify(selection, null, 2) + '\n');
      return { ...selection, manifest: changedFile };
    });
    dotnetStep('compile-editor', 'UnrealBuildTool', [config.editorTarget, 'Win64', 'Development', `-Project=${project}`, '-WaitMutex', '-NoHotReload']);
    editorRun('blueprint-glue', ['-run=TNWKBlueprintGlue', '-Root=/Game', '-nullrhi', '-nosound']);
    const lintArgs = selection.mode === 'changed' ? ['-changed', `-ChangedPackagesFile=${changedFile}`] : ['-all'];
    editorRun('content-lint', ['-run=TNWKLint', ...lintArgs, '-nullrhi', '-nosound', `-Report=${path.join(runRoot, 'lint.json')}`]);
    for (const context of ['editor', 'client']) {
      const exportPath = path.join(runRoot, `automation-${context}`);
      const args = context === 'client' ? [config.maps[0], '-game'] : [];
      editorRun(`automation-${context}`, [...args, '-nullrhi', '-nosound', '-ExecCmds=Automation RunTests TNWK', '-TestExit=Automation Test Queue Empty', `-ReportExportPath=${exportPath}`]);
      step(`automation-${context}-evidence`, () => validateAutomationReport(path.join(exportPath, 'index.json')));
    }
  }

  function requireGate() {
    const filename = path.join(runRoot, 'gate.json');
    if (!fs.existsSync(filename)) throw new Blocked('Run Gate successfully with this same run-id before Package.');
    const previous = readJson(filename);
    if (previous.status !== 'passed' || previous.sourceFingerprint !== report.sourceFingerprint) throw new Blocked('Gate did not pass for these exact source inputs; run a new Gate before packaging.');
  }

  function packageBuild() {
    step('gate-evidence', requireGate);
    let featureSelection;
    step('feature-map-selection', () => {
      featureSelection = featureMaps(root, config.maps, values['with-valley'], config.worldStreaming);
      return featureSelection;
    });
    let cache;
    const cacheName = `${path.basename(config.project, '.uproject')}_PCD3D_SM5.stable.upipelinecache`;
    step('stable-pso-cache', () => {
      cache = requireStableCache(root, config.psoManifest, readJson(path.join(root, 'Build/EnginePatches.json')));
      return { cache: cache.manifest.cache, sha256: cache.manifest.sha256, routes: cache.manifest.routes, materialMisses: cache.manifest.materialMisses, bytes: cache.bytes };
    });
    step('bundled-cache-location', () => {
      const expected = path.join(root, 'Content/PipelineCaches/Windows', cacheName);
      if (cache.cache !== expected) throw new Error(`The verified stable cache must use Unreal's expected location and filename: ${expected}`);
    });
    dotnetStep('package-development', 'AutomationTool', ['BuildCookRun', `-project=${project}`, '-noP4', '-platform=Win64', '-clientconfig=Development', `-target=${config.gameTarget}`, '-build', '-cook', `-map=${featureSelection.maps.join('+')}`, '-stage', '-pak', '-archive', `-archivedirectory=${path.join(runRoot, 'Package')}`, '-unattended', '-utf8output']);
    step('package-and-symbols', () => {
      const outputs = files(path.join(runRoot, 'Package'));
      const executables = outputs.filter(name => name.endsWith('.exe'));
      const symbols = outputs.filter(name => name.endsWith('.pdb'));
      if (!executables.length || !symbols.length) throw new Error('Packaged executables and PDB symbols must both be present.');
      const gameExecutable = executables.find(name => name.replace(/\\/g, '/').endsWith(`/Binaries/Win64/${config.gameTarget}.exe`)) ?? executables.find(name => path.basename(name) === config.gameTarget + '.exe');
      if (!gameExecutable) throw new Error('The packaged game executable cannot be identified in the artifact list.');
      const stagedUfs = path.join(runRoot, 'Package/Windows/Manifest_UFSFiles_Win64.txt');
      const stagedCache = `${path.basename(config.project, '.uproject')}/Content/PipelineCaches/Windows/${cacheName}`;
      const stagedUfsSha256 = confirmStagedCache(stagedUfs, stagedCache);
      const manifest = { schemaVersion: 1, buildId: runId, configuration: 'Development', maps: featureSelection.maps, features: featureSelection.features, gameExecutable: path.relative(runRoot, gameExecutable), engine: readJson(path.join(root, 'Build/EnginePatches.json')), sourceFingerprint: report.sourceFingerprint, cacheSha256: cache.manifest.sha256, stagedCache, stagedUfsSha256, executables: executables.map(name => path.relative(runRoot, name)), symbols: symbols.map(name => path.relative(runRoot, name)) };
      fs.writeFileSync(path.join(runRoot, 'package-manifest.json'), JSON.stringify(manifest, null, 2) + '\n');
      return manifest;
    });
  }

  function psoSeedPackage() {
    report.evidenceScope = 'Development artifact for PSO recording only; not Package, Nightly, WorldStreamingChecks or QA acceptance';
    let policy;
    let gateReport;
    step('pso-seed-matching-gate', () => {
      policy = seedShaderPolicy(root);
      const filename = path.join(runRoot, 'gate.json');
      if (!fs.existsSync(filename)) throw new Blocked('Run Gate with --for-pso-seed under this run-id before PsoSeedPackage.');
      gateReport = readJson(filename);
      requireSeedGate(gateReport, report.sourceFingerprint, policy);
      rejectBundledCaches(root);
      return { gateReportSha256: shaFile(filename), shaderPolicy: policy };
    });
    let selected;
    step('pso-seed-map-selection', () => {
      selected = featureMaps(root, config.maps, values['with-valley'], config.worldStreaming);
      return selected;
    });
    const seedRoot = path.join(runRoot, 'PsoSeed');
    const archive = path.join(seedRoot, 'Artifact');
    const cooked = path.join(seedRoot, 'Saved/Cooked/Windows');
    const projectLibrary = path.basename(config.project, '.uproject');
    const uatLogs = path.join(seedRoot, 'UATLogs');
    const logEnvironment = { uebp_LogFolder: uatLogs, uebp_FinalLogFolder: uatLogs };
    const cook = { nonce: randomUUID(), startedMs: Date.now(), startedAt: new Date().toISOString(), sourceFingerprint: report.sourceFingerprint };
    const args = ['BuildCookRun', `-project=${project}`, '-noP4', '-platform=Win64', '-clientconfig=Development', `-target=${config.gameTarget}`, '-build', '-cook', `-map=${selected.maps.join('+')}`, `-CookOutputDir=${cooked}`, `-stagingdirectory=${path.join(seedRoot, 'Staged')}`, '-stage', '-pak', '-archive', `-archivedirectory=${archive}`, `-AdditionalCookerOptions=${policy.runtimeConfigOverrides.join(' ')}`, '-unattended', '-utf8output'];
    step('pso-seed-fresh-output', () => {
      if (fs.existsSync(seedRoot)) throw new Blocked('PSO seed output already exists; use a new run-id instead of reusing cook or metadata files.');
      fs.mkdirSync(seedRoot);
      fs.writeFileSync(path.join(seedRoot, 'cook-inputs.json'), JSON.stringify({ artifactKind: 'pso-seed', purpose: 'pso-recording-seed', runId, ...cook, shaderPolicy: policy, maps: selected.maps, tool: 'AutomationTool', arguments: args, logEnvironment }, null, 2) + '\n');
      return { output: seedRoot, cookedDirectory: cooked, cookNonce: cook.nonce };
    });
    dotnetStep('pso-seed-build-cook-stage', 'AutomationTool', args, logEnvironment);
    cook.finishedMs = Date.now();
    cook.finishedAt = new Date().toISOString();
    const assertSameInputs = () => {
      if (fingerprint(root) !== report.sourceFingerprint) throw new Error('Source fingerprint changed after the seed cook; no seed manifest may be issued.');
      if (seedShaderPolicy(root).fingerprint !== policy.fingerprint) throw new Error('The pre-Gate shader settings changed during the seed cook.');
      rejectBundledCaches(root);
      return { sourceFingerprint: report.sourceFingerprint, unchanged: true };
    };
    step('pso-seed-post-cook-inputs', assertSameInputs);
    let snapshot;
    step('pso-seed-fresh-metadata', () => {
      snapshot = snapshotCookMetadata(cooked, projectLibrary, cook);
      return { metadataDirectory: snapshot.metadataRoot, files: snapshot.records.map(({ source, ...record }) => record) };
    });
    report.psoSeedPolicy = policy;
    const nativeReport = path.join(seedRoot, 'Evidence/native-shader-validation.json');
    editorRun('pso-seed-native-shader-authentication', ['-run=TNWKValidateSeedShaders', `-CookedMetadataDir=${snapshot.metadataRoot}`, `-ProjectLibrary=${projectLibrary}`, `-Report=${nativeReport}`, '-nullrhi', '-nosound']);
    step('pso-seed-authenticated-evidence', () => {
      const engine = readJson(path.join(root, 'Build/EnginePatches.json'));
      authenticateSeedMetadata(snapshot, readJson(nativeReport), engine, projectLibrary);
      assertSameInputs();
      const copied = copySeedEvidence(snapshot, path.join(seedRoot, 'Evidence/CookedMetadata'));
      const logEvidence = copySeedEvidence(snapshotSeedLogs(uatLogs, path.join(runRoot, `${mode}.pso-seed-build-cook-stage.log`), cook), path.join(seedRoot, 'Evidence/Logs'));
      const outputs = files(archive);
      const executable = outputs.find(name => name.replace(/\\/g, '/').endsWith(`/Binaries/Win64/${config.gameTarget}.exe`)) ?? outputs.find(name => path.basename(name) === config.gameTarget + '.exe');
      const symbols = outputs.filter(name => name.endsWith('.pdb'));
      const stagedUfs = outputs.find(name => path.basename(name) === 'Manifest_UFSFiles_Win64.txt');
      if (!executable || !symbols.length || !stagedUfs) throw new Error('Seed must archive its Development executable, symbols, and Win64 UFS staging list.');
      if (/\.upipelinecache\b/i.test(fs.readFileSync(stagedUfs, 'utf8')) || outputs.some(name => /\.upipelinecache$/i.test(name))) throw new Error('Seed archive contains a pipeline cache.');
      const artifact = filename => ({ path: path.relative(seedRoot, filename).replace(/\\/g, '/'), bytes: fs.statSync(filename).size, sha256: shaFile(filename) });
      const executableEvidence = artifact(executable);
      const manifest = { schemaVersion: 1, artifactKind: 'pso-seed', purpose: 'pso-recording-seed', status: 'seed-only', configuration: 'Development', buildId: runId, engine, shaderFormat: 'PCD3D_SM5', sourceFingerprint: report.sourceFingerprint, gateReportSha256: shaFile(path.join(runRoot, 'gate.json')), shaderPolicy: policy, maps: selected.maps, features: selected.features, gameExecutable: executableEvidence.path, artifacts: { executable: executableEvidence, symbols: symbols.map(artifact), stageManifest: artifact(stagedUfs) }, cook: { ...cook, cookedDirectory: path.relative(seedRoot, cooked).replace(/\\/g, '/'), commandInputs: { path: 'cook-inputs.json', sha256: shaFile(path.join(seedRoot, 'cook-inputs.json')) } }, stableKeyEvidence: copied, logs: logEvidence, nativeValidation: { path: 'Evidence/native-shader-validation.json', sha256: shaFile(nativeReport) }, restrictions: ['PSO recording only', 'not a normal Package artifact', 'not for Nightly or WorldStreamingChecks', 'not a Shipping or acceptance artifact'] };
      fs.writeFileSync(path.join(seedRoot, 'pso-seed-manifest.json'), JSON.stringify(manifest, null, 2) + '\n');
      return { manifest: path.join(seedRoot, 'pso-seed-manifest.json'), artifactKind: manifest.artifactKind, purpose: manifest.purpose, evidenceCount: copied.length };
    });
  }

  function referenceMachineCheck(id = 'reference-machine') {
    return step(id, () => {
      const script = [
        '$ErrorActionPreference = "Stop"',
        '$ProgressPreference = "SilentlyContinue"',
        'Add-Type -TypeDefinition \'using System; using System.Runtime.InteropServices; public static class TNWKPower { [StructLayout(LayoutKind.Sequential)] public struct Status { public byte ACLineStatus; public byte BatteryFlag; public byte BatteryLifePercent; public byte SystemStatusFlag; public uint BatteryLifeTime; public uint BatteryFullLifeTime; } [DllImport("kernel32.dll")] public static extern bool GetSystemPowerStatus(out Status status); }\'',
        '$power = New-Object TNWKPower+Status',
        'if (-not [TNWKPower]::GetSystemPowerStatus([ref]$power)) { throw "Cannot read mains power" }',
        '$system = Get-CimInstance Win32_ComputerSystem',
        '$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1',
        '$gpu = Get-CimInstance Win32_VideoController | Where-Object Name -Like "*Iris*Xe*" | Select-Object -First 1',
        '[pscustomobject]@{model=$system.Model;processor=$cpu.Name;adapter=$gpu.Name;driverVersion=$gpu.DriverVersion;mains=($power.ACLineStatus -eq 1)} | ConvertTo-Json -Compress',
      ].join('\n');
      const text = execFileSync('powershell.exe', ['-NoProfile', '-NonInteractive', '-EncodedCommand', Buffer.from(script, 'utf16le').toString('base64')], { windowsHide: true, encoding: 'utf8', timeout: 30000 });
      const actual = JSON.parse(text);
      verifyReference(actual, config.referenceMachine);
      return { identity: actual, performanceNumbersCollected: false, soak: 'not run; US-QA-01 owns thermal qualification' };
    });
  }

  function worldStreaming() {
    report.evidenceScope = 'US-WLD-01 structural Development checks on the pinned laptop; no thermal/p99/PresentMon acceptance';
    if (!values['with-valley']) throw new Blocked('WorldStreamingChecks requires the explicit --with-valley Development feature.');
    const world = config.worldStreaming;
    step('valley-assets', () => featureMaps(root, config.maps, true, world));
    let packaged;
    step('valley-package-evidence', () => {
      packaged = packagedWorldRun(root, runRoot, report.sourceFingerprint, world);
      return { packageManifestSha256: packaged.manifestSha256, executable: packaged.executable, executableSha256: packaged.executableSha256 };
    });
    const machine = referenceMachineCheck();
    const baselinePath = path.join(runRoot, 'world.editor-game-toggle.json');
    const packagedPath = path.join(runRoot, 'world.packaged-toggle.json');
    const runtimeArgs = ['-d3d12', '-sm5', '-windowed', '-ResX=1920', '-ResY=1080', '-unattended', '-nopause', '-nosplash', '-stdout', '-FullStdOutLogOutput'];
    editorRun('world-editor-toggle', [world.map, '-game', ...runtimeArgs, `-UserDir=${path.join(runRoot, 'Profiles/editor-toggle')}`, `-TNWKDataLayerToggleReport=${baselinePath}`, '-TNWKDataLayerToggleExit']);
    let baseline;
    step('world-editor-toggle-evidence', () => {
      baseline = readJson(baselinePath);
      const result = toggleReport(baseline, world);
      const provenance = { schemaVersion: 1, runId, invocationKind: 'editor-game', sourceFingerprint: report.sourceFingerprint, engine: readJson(path.join(root, 'Build/EnginePatches.json')), referenceMachine: machine.identity, reportSha256: shaFile(baselinePath), map: world.map, layer: world.dataLayer, transitionCount: result.transitionCount };
      fs.writeFileSync(path.join(runRoot, 'world.editor-game-provenance.json'), JSON.stringify(provenance, null, 2) + '\n');
      return provenance;
    });
    referenceMachineCheck('machine-before-packaged-toggle');
    processStep('world-packaged-toggle', packaged.executable, [world.map, ...runtimeArgs, `-UserDir=${path.join(runRoot, 'Profiles/packaged-toggle')}`, `-TNWKDataLayerToggleReport=${packagedPath}`, `-TNWKDataLayerToggleReference=${baselinePath}`, '-TNWKDataLayerToggleExit'], config.automationTimeoutSeconds);
    step('world-toggle-comparison', () => {
      const result = compareToggleReports(baseline, readJson(packagedPath), world);
      return { ...result, baselineSha256: shaFile(baselinePath), packagedSha256: shaFile(packagedPath), packageManifestSha256: packaged.manifestSha256 };
    });
    if (!Number.isSafeInteger(world.repetitions) || world.repetitions < 10) throw new Error('The authored WLD traversal check requires at least ten passes per route.');
    for (const route of world.routes) {
      for (let repetition = 1; repetition <= world.repetitions; repetition += 1) {
        const id = `${route.id.toLowerCase()}-${String(repetition).padStart(2, '0')}`;
        const filename = path.join(runRoot, `world.route.${id}.json`);
        referenceMachineCheck(`machine-before-${id}`);
        processStep(`world-route-${id}`, packaged.executable, [world.map, ...runtimeArgs, `-UserDir=${path.join(runRoot, `Profiles/${id}`)}`, `-TNWKStreamingRange=${world.streamingProfile}`, `-TNWKValleyRoute=${route.id}`, `-TNWKValleyRouteReport=${filename}`, '-TNWKValleyRouteExit'], world.routeTimeoutSeconds);
        step(`world-route-${id}-evidence`, () => ({ ...routeReport(readJson(filename), route, world), reportSha256: shaFile(filename), repetition }));
      }
    }
    referenceMachineCheck('machine-after-world-checks');
  }

  function nightly() {
    step('nightly-artifact-type', () => {
      const manifest = path.join(runRoot, 'package-manifest.json');
      if (fs.existsSync(manifest)) rejectSeedArtifact(readJson(manifest), 'Nightly');
      if (!fs.existsSync(manifest) && fs.existsSync(path.join(runRoot, 'PsoSeed/pso-seed-manifest.json'))) throw new Blocked('PSO seed artifacts cannot satisfy Nightly; run normal Package with the qualified stable cache.');
    });
    referenceMachineCheck();
    step('owner-approved-infrastructure', () => {
      const policy = readJson(inside(root, config.nightlyPolicy));
      if (policy.ownerApproved !== true || !policy.ciProvider || !policy.referenceRunnerId || !policy.artifactStore || !policy.symbolStore || !policy.qaRunner) throw new Blocked('Nightly is blocked: owner-approved CI provider, runner access, artifact store, symbol store and US-QA-01 runner are required. No service, account or scheduled task has been installed.');
      throw new Blocked('The US-QA-01 runner invocation and reviewed deployment/retention adapter are not implemented. No deployment or performance run was attempted.');
    });
  }

  try {
    if (mode === 'local') localChecks();
    else if (mode === 'gate') gate();
    else if (mode === 'package') packageBuild();
    else if (mode === 'pso-seed-package') psoSeedPackage();
    else if (mode === 'world-streaming') worldStreaming();
    else nightly();
    report.status = 'passed';
  } catch (error) {
    report.status = error instanceof Blocked ? 'blocked' : 'failed';
    report.reason = error.message;
    process.exitCode = error instanceof Blocked ? 2 : 1;
  } finally {
    report.finishedAt = new Date().toISOString();
    report.elapsedSeconds = (Date.parse(report.finishedAt) - Date.parse(report.startedAt)) / 1000;
    fs.writeFileSync(reportFile, JSON.stringify(report, null, 2) + '\n');
    fs.writeFileSync(path.join(runRoot, `${mode}.junit.xml`), junit(report));
    console.log(`${mode}: ${report.status}; ${reportFile}`);
    if (report.reason) console.error(report.reason);
  }
}

if (require.main === module) {
  try { main(); } catch (error) { console.error(error.message); process.exitCode = 1; }
}

module.exports = { main };
