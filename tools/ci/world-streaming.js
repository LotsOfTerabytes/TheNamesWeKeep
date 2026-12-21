'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { createHash } = require('node:crypto');
const { Blocked, inside, readJson } = require('./lib');

function shaFile(filename) {
  return createHash('sha256').update(fs.readFileSync(filename)).digest('hex');
}

function featureMaps(root, baseMaps, enabled, config) {
  if (!enabled) return { maps: [...baseMaps], features: [] };
  for (const relative of config.requiredAssets) {
    const filename = inside(root, relative);
    if (!fs.existsSync(filename) || fs.statSync(filename).size === 0) throw new Blocked(`US-WLD-01: requested valley asset is unavailable: ${relative}`);
    const descriptor = fs.openSync(filename, 'r');
    const header = Buffer.alloc(128);
    let length;
    try { length = fs.readSync(descriptor, header, 0, header.length, 0); } finally { fs.closeSync(descriptor); }
    if (header.subarray(0, length).toString('utf8').startsWith('version https://git-lfs.github.com/spec/v1')) throw new Blocked(`US-WLD-01: LFS asset bytes have not been fetched: ${relative}`);
  }
  return { maps: [...new Set([...baseMaps, config.map])], features: [config.feature] };
}

function toggleReport(document, expected) {
  if (document.formatVersion !== 1 || document.passed !== true || document.failure !== '' || document.map !== expected.map || document.layer !== expected.dataLayer || !Array.isArray(document.transitions) || document.transitions.length !== 100) throw new Error('Data Layer report must complete 100 transitions successfully for the configured map and layer.');
  let activated;
  for (const [index, entry] of document.transitions.entries()) {
    if (!entry || entry.activated !== (index % 2 === 0) || !Array.isArray(entry.actors) || entry.actors.some(id => typeof id !== 'string' || !id.trim()) || new Set(entry.actors).size !== entry.actors.length || JSON.stringify(entry.actors) !== JSON.stringify([...entry.actors].sort())) throw new Error(`Data Layer transition ${index + 1} has invalid activation state or unsorted/duplicate identities.`);
    if (entry.activated) {
      if (!entry.actors.length) throw new Error(`Activated Data Layer transition ${index + 1} is empty.`);
      if (activated && JSON.stringify(activated) !== JSON.stringify(entry.actors)) throw new Error(`Activated actors changed at transition ${index + 1}.`);
      activated = entry.actors;
    } else if (entry.actors.length) throw new Error(`Unloaded Data Layer transition ${index + 1} still has actors.`);
  }
  return { transitions: document.transitions, transitionCount: 100, activatedActorIds: [...activated] };
}

function compareToggleReports(baseline, packaged, expected) {
  const original = toggleReport(baseline, expected);
  const candidate = toggleReport(packaged, expected);
  for (let index = 0; index < original.transitions.length; index += 1) {
    const left = original.transitions[index];
    const right = candidate.transitions[index];
    if (left.activated !== right.activated || JSON.stringify(left.actors) !== JSON.stringify(right.actors)) throw new Error(`Packaged Data Layer identities differ from editor-game baseline at transition ${index + 1}.`);
  }
  return { comparedTransitions: 100, activatedActorIds: candidate.activatedActorIds, comparison: 'editor-game against packaged Development runtime' };
}

function routeReport(document, route, config) {
  const finiteFields = ['expectedDistanceMeters', 'distanceMeters', 'commandedSpeedMetersPerSecond', 'streamingRangeMeters', 'preparationSeconds', 'elapsedRouteSeconds', 'worstGameFrameMs'];
  const counters = ['floorSamples', 'missingFloorSamples', 'detailArrivalSamples', 'missingDetailArrivalSamples'];
  if (document.schemaVersion !== 1 || document.route !== route.id || document.status !== 'completed' || document.reason !== '' || document.scope !== 'development-diagnostics' || finiteFields.some(name => !Number.isFinite(document[name]) || document[name] < 0) || counters.some(name => !Number.isSafeInteger(document[name]) || document[name] < 0)) throw new Error(`${route.id}: failed, incomplete or malformed traversal report.`);
  if (Math.abs(document.expectedDistanceMeters - route.distanceMeters) > 0.001 || Math.abs(document.distanceMeters - route.distanceMeters) > 0.001 || Math.abs(document.commandedSpeedMetersPerSecond - config.commandedSpeedMetersPerSecond) > 0.000001 || Math.abs(document.streamingRangeMeters - config.streamingRangeMeters) > 0.001) throw new Error(`${route.id}: route distance, speed or streaming range differs from the requested profile.`);
  const minimumSamples = Math.ceil(route.distanceMeters / config.sampleSpacingMeters) + 1;
  if (document.floorSamples < minimumSamples || document.detailArrivalSamples < minimumSamples || document.missingFloorSamples !== 0 || document.missingDetailArrivalSamples !== 0 || document.elapsedRouteSeconds <= 0 || document.worstGameFrameMs <= 0) throw new Error(`${route.id}: missing floor/detail arrivals, incomplete station coverage or invalid timing.`);
  if (document.detailArrivalRadiusMeters !== config.detailArrivalRadiusMeters) throw new Error(`${route.id}: detail probe radius is missing or does not match its contract.`);
  return {
    route: route.id, distanceMeters: document.distanceMeters, floorSamples: document.floorSamples,
    detailArrivalSamples: document.detailArrivalSamples, missingFloorSamples: 0, missingDetailArrivalSamples: 0,
    elapsedRouteSeconds: document.elapsedRouteSeconds, preparationSeconds: document.preparationSeconds,
    worstGameTickGapMs: document.worstGameFrameMs, scope: 'structural development diagnostics',
    performanceAcceptance: 'not evaluated: no thermal soak, presented timing, request-to-ready p99, HLOD inspection or WPR attribution in this check',
  };
}

function packagedWorldRun(root, runRoot, fingerprint, featureConfig) {
  const filename = path.join(runRoot, 'package-manifest.json');
  if (!fs.existsSync(filename)) throw new Blocked('WorldStreamingChecks requires the package manifest produced by Package under this run-id.');
  const manifest = readJson(filename);
  require('./pso-seed').rejectSeedArtifact(manifest, 'WorldStreamingChecks');
  if (manifest.schemaVersion !== 1 || manifest.configuration !== 'Development' || manifest.sourceFingerprint !== fingerprint || !manifest.features?.includes(featureConfig.feature) || !manifest.maps?.includes(featureConfig.map) || typeof manifest.gameExecutable !== 'string') throw new Blocked('The Development package does not declare this valley feature/map and exact source fingerprint.');
  const executable = inside(runRoot, manifest.gameExecutable);
  const packageRoot = path.join(runRoot, 'Package');
  const relative = path.relative(packageRoot, executable);
  if (!relative || relative.startsWith('..') || path.isAbsolute(relative) || !fs.existsSync(executable) || path.extname(executable).toLowerCase() !== '.exe') throw new Error('Packaged executable is missing or outside the recorded package directory.');
  return { executable, manifest, manifestSha256: shaFile(filename), executableSha256: shaFile(executable) };
}

module.exports = { shaFile, featureMaps, toggleReport, compareToggleReports, routeReport, packagedWorldRun };
