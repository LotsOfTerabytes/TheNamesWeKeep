'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { createHash } = require('node:crypto');
const { spawnSync } = require('node:child_process');

class Blocked extends Error {}
const readJson = filename => JSON.parse(fs.readFileSync(filename, 'utf8').replace(/^\uFEFF/, ''));
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const canonicalText = bytes => bytes.toString('utf8').replace(/\r\n/g, '\n');
const xml = value => String(value).replace(/[<>&"']/g, c => ({'<': '&lt;', '>': '&gt;', '&': '&amp;', '"': '&quot;', "'": '&apos;'}[c]));

function inside(root, relative) {
  if (typeof relative !== 'string' || !relative || path.isAbsolute(relative) || /^[A-Za-z]:|^[\\/]{2}/.test(relative)) throw new Error(`Expected a relative project path: ${relative}`);
  const result = path.resolve(root, relative);
  const traversal = path.relative(root, result);
  if (path.isAbsolute(traversal) || traversal === '..' || traversal.startsWith('..' + path.sep) || traversal === '') throw new Error(`Path escapes the project: ${relative}`);
  return result;
}

function files(directory) {
  if (!fs.existsSync(directory)) return [];
  return fs.readdirSync(directory, { withFileTypes: true }).sort((a, b) => a.name.localeCompare(b.name)).flatMap(entry => {
    const filename = path.join(directory, entry.name);
    if (entry.isSymbolicLink()) throw new Error(`Pipeline inputs must not be symlinks: ${filename}`);
    return entry.isDirectory() ? files(filename) : entry.isFile() ? [filename] : [];
  });
}

function fingerprint(root) {
  const hash = createHash('sha256');
  const generatedCookLogs = new Set([
    'build/windows/fileopenorder/cookeropenorder.log',
    'build/windows/fileopenorder/editoropenorder.log',
  ]);
  const names = ['Source', 'Config', 'Build', 'tools', 'world-state', 'docs']
    .flatMap(name => files(path.join(root, name)))
    .filter(filename => !generatedCookLogs.has(path.relative(root, filename).replace(/\\/g, '/').toLowerCase()));
  for (const name of ['TheNamesWeKeep.uproject', 'DESIGN.md', 'AGENTS.md', 'CLAUDE.md', 'EnginePatches.md']) {
    if (fs.existsSync(path.join(root, name))) names.push(path.join(root, name));
  }
  for (const filename of names.sort()) {
    hash.update(path.relative(root, filename).replace(/\\/g, '/')).update('\0').update(fs.readFileSync(filename)).update('\0');
  }
  const buffer = Buffer.allocUnsafe(1024 * 1024);
  for (const filename of ['Content', 'Plugins'].flatMap(directory => files(path.join(root, directory)))) {
    hash.update(path.relative(root, filename).replace(/\\/g, '/')).update('\0');
    const descriptor = fs.openSync(filename, 'r');
    try {
      let length;
      while ((length = fs.readSync(descriptor, buffer, 0, buffer.length, null)) > 0) hash.update(buffer.subarray(0, length));
    } finally { fs.closeSync(descriptor); }
    hash.update('\0');
  }
  return hash.digest('hex');
}

function validateLintPolicy(rulesDocument, exceptionsDocument, now = new Date()) {
  if (rulesDocument.schemaVersion !== 1 || !Array.isArray(rulesDocument.rules) || exceptionsDocument.schemaVersion !== 1 || !Array.isArray(exceptionsDocument.exceptions)) {
    throw new Error('Lint rules and exceptions must use schemaVersion 1 and contain arrays.');
  }
  const rules = new Map();
  for (const rule of rulesDocument.rules) {
    if (!/^[A-Za-z][A-Za-z0-9.]+$/.test(rule.id) || rules.has(rule.id) || !rule.owner || !rule.fix || !['active', 'inactive'].includes(rule.status)) throw new Error(`Invalid or duplicate lint rule: ${rule.id}`);
    if (rule.status === 'inactive' && !/^US-[A-Z]+-\d+$/.test(rule.waitingFor ?? '')) throw new Error(`${rule.id}: inactive rules must name the pending story.`);
    if (rule.status === 'active' && !['TNWKLint', 'TNWKBlueprintGlue', 'world-state-validator'].includes(rule.backend)) throw new Error(`${rule.id}: active rules must name a supported executable backend.`);
    rules.set(rule.id, rule);
  }
  const seen = new Set();
  const today = now.toISOString().slice(0, 10);
  for (const exception of exceptionsDocument.exceptions) {
    const key = `${exception.rule}:${exception.asset}`;
    if (!rules.has(exception.rule) || seen.has(key) || !/^\/[A-Za-z0-9_]+(?:\/[A-Za-z0-9_]+)+$/.test(exception.asset ?? '') ||
        !exception.reason?.trim() || !exception.approvedBy?.trim() || exception.owner !== rules.get(exception.rule).owner) throw new Error(`Invalid, unowned or duplicate exception: ${key}`);
    if (['TempAssets', 'FactOwnership'].includes(exception.rule)) throw new Error(`${key}: this project invariant cannot be waived by a lint exception.`);
    const dates = [exception.createdOn, exception.expiresOn];
    if (!dates.every(value => /^\d{4}-\d{2}-\d{2}$/.test(value ?? '') && !Number.isNaN(Date.parse(`${value}T00:00:00Z`)) && new Date(`${value}T00:00:00Z`).toISOString().startsWith(value))) throw new Error(`${key}: invalid exception date.`);
    const days = (Date.parse(exception.expiresOn) - Date.parse(exception.createdOn)) / 86400000;
    if (days <= 0 || days > 14 || exception.createdOn > today || exception.expiresOn <= today) throw new Error(`${key}: exception expired, future-dated or longer than 14 days; expiry is 00:00 UTC.`);
    seen.add(key);
  }
  return { active: [...rules.values()].filter(rule => rule.status === 'active'), inactive: [...rules.values()].filter(rule => rule.status === 'inactive') };
}

function findTempChains(graph, roots) {
  const queue = roots.map(root => [root]);
  const visited = new Set();
  const findings = [];
  for (let index = 0; index < queue.length; index += 1) {
    const chain = queue[index];
    const current = chain.at(-1);
    if (visited.has(current)) continue;
    visited.add(current);
    if (current.split('/').at(-1).startsWith('TEMP_')) findings.push(chain);
    for (const dependency of graph[current] ?? []) queue.push([...chain, dependency]);
  }
  return findings;
}

function selectChangedPackages(changedPaths) {
  const packages = new Set();
  const reasons = [];
  for (const original of changedPaths) {
    if (typeof original !== 'string') throw new Error('Changed paths must be strings.');
    const filename = original.replace(/\\/g, '/');
    if (path.posix.isAbsolute(filename) || path.win32.isAbsolute(filename) || filename.startsWith('../') || path.posix.normalize(filename) !== filename) throw new Error(`Invalid changed project path: ${original}`);
    if (/^(?:Source|Config|Build\/Lint|tools\/ci|Plugins)\//.test(filename) || /\.(?:uproject|uplugin)$/i.test(filename)) {
      reasons.push(`${filename}: source, policy, configuration or plugin changes require a full scan`);
      continue;
    }
    const asset = /^Content\/(.+)\.(?:uasset|umap|ubulk|uexp|uptnl)$/i.exec(filename);
    if (asset) {
      if (!/^[A-Za-z0-9_]+(?:\/[A-Za-z0-9_]+)*$/.test(asset[1])) reasons.push(`${filename}: unsupported package spelling requires a full scan`);
      else packages.add('/Game/' + asset[1]);
    }
  }
  return { mode: reasons.length ? 'all' : 'changed', packages: [...packages].sort(), reasons };
}

function requireStableCache(root, manifestPath, enginePin) {
  const filename = inside(root, manifestPath);
  if (!fs.existsSync(filename)) throw new Blocked(`US-ENG-03: recorded stable-cache manifest is missing: ${manifestPath}`);
  const manifest = readJson(filename);
  if (manifest.schemaVersion !== 1 || manifest.engineVersion !== enginePin.version || manifest.engineChangelist !== enginePin.changelist ||
      manifest.platform !== 'PCD3D_SM5' || !manifest.recordedBuildId || !Array.isArray(manifest.routes) || !manifest.routes.length ||
      !Array.isArray(manifest.materialMisses) || !Array.isArray(manifest.sourceRecordings) || !manifest.sourceRecordings.length) throw new Error('Stable-cache manifest is incomplete or does not match the pinned Win64 SM5 build.');
  for (const recording of manifest.sourceRecordings) {
    if (!recording.routeId || !manifest.routes.includes(recording.routeId) || !recording.buildId || recording.pipelineCount <= 0 ||
        !recording.log || !fs.existsSync(inside(root, recording.log))) throw new Error('Every PSO recording must identify a route, build, positive pipeline count and existing log.');
  }
  const cache = inside(root, manifest.cache);
  if (!fs.existsSync(cache)) throw new Blocked(`Stable cache is missing: ${manifest.cache}`);
  const bytes = fs.readFileSync(cache);
  if (bytes.length <= 57 || bytes.readBigUInt64LE(0) !== 0x5049504543414348n || sha256(bytes) !== manifest.sha256) throw new Error('Stable cache is empty, is not a PIPECACH file, or its SHA-256 differs from the recorded manifest.');
  const tableOffset = bytes.readBigUInt64LE(33);
  if (tableOffset < 49n || tableOffset + 8n > BigInt(bytes.length)) throw new Error('Stable-cache table offset is outside the cache.');
  if (bytes.readBigUInt64LE(Number(tableOffset)) !== 0x544F435354415232n) throw new Error('Stable-cache table-of-contents magic is invalid.');
  return { manifest, cache, bytes: bytes.length };
}

function confirmStagedCache(manifestFile, expectedPath) {
  const bytes = fs.readFileSync(manifestFile);
  const staged = bytes.toString('utf8').split(/\r?\n/).map(line =>
    line.split('\t', 1)[0].replace(/\\/g, '/').replace(/^\uFEFF/, ''));
  if (!staged.includes(expectedPath)) {
    throw new Error(`The archived Win64 UFS manifest is missing the engine’s bundled PSO path: ${expectedPath}`);
  }
  return sha256(bytes);
}

function verifyReference(actual, expected) {
  const problems = [];
  if (actual.model !== expected.model) problems.push('model');
  if (!actual.processor?.includes(expected.processorContains)) problems.push('processor');
  if (!actual.adapter?.includes(expected.adapterContains)) problems.push('adapter');
  if (actual.driverVersion !== expected.driverVersion) problems.push('driver');
  if (expected.requireMains && actual.mains !== true) problems.push('mains power');
  if (problems.length) throw new Blocked(`wrong machine: ${problems.join(', ')}; no performance measurements may be accepted.`);
  return true;
}

function validateAutomationReport(filename) {
  if (!fs.existsSync(filename)) throw new Error(`Automation did not export its report: ${filename}`);
  const report = readJson(filename);
  const totals = ['succeeded', 'succeededWithWarnings', 'failed', 'notRun', 'inProcess'].map(key => report[key] ?? 0);
  const succeeded = totals[0] + totals[1];
  if (totals.some(value => !Number.isInteger(value) || value < 0) || !Array.isArray(report.tests) || !report.tests.length ||
      succeeded !== report.tests.length || totals.slice(2).some(value => value > 0) ||
      report.tests.some(test => !['Success', 'SuccessWithWarnings'].includes(test.state) || (test.errors ?? 0) !== 0)) throw new Error('Automation reported failures, unrun tests, zero executed tests or an unsupported report shape.');
  return { succeeded, succeededWithWarnings: totals[1], failed: totals[2] };
}

function runProcess(exe, args, options) {
  const began = Date.now();
  const result = spawnSync(exe, args, {
    cwd: options.cwd, shell: false, windowsHide: true, encoding: 'utf8',
    timeout: options.timeoutSeconds * 1000, maxBuffer: 64 * 1024 * 1024,
    env: options.env ?? process.env,
  });
  const output = `Command: ${exe}\nArguments: ${JSON.stringify(args)}\n\nSTDOUT\n${result.stdout ?? ''}\nSTDERR\n${result.stderr ?? ''}\n${result.error ? `PROCESS ERROR\n${result.error.message}\n` : ''}`;
  fs.writeFileSync(options.log, output);
  if (result.error || result.status !== 0) throw new Error(`${options.name} failed (${result.status ?? result.error?.code}); see ${options.log}`);
  return { elapsedSeconds: (Date.now() - began) / 1000, log: options.log };
}

function junit(report) {
  const cases = report.steps.map(step => {
    const body = step.status === 'failed' ? `<failure message="${xml(step.reason)}"/>` : step.status === 'blocked' ? `<skipped message="${xml(step.reason)}"/>` : '';
    return `<testcase classname="TNWK.CI.${xml(report.mode)}" name="${xml(step.id)}" time="${step.elapsedSeconds ?? 0}">${body}</testcase>`;
  });
  for (const pending of report.pending) cases.push(`<testcase classname="TNWK.CI.Pending" name="${xml(pending.id)}"><skipped message="${xml(pending.reason)}"/></testcase>`);
  return `<?xml version="1.0" encoding="utf-8"?>\n<testsuite name="TNWK.${xml(report.mode)}" tests="${cases.length}" failures="${report.steps.filter(s => s.status === 'failed').length}" skipped="${report.pending.length + report.steps.filter(s => s.status === 'blocked').length}">\n${cases.join('\n')}\n</testsuite>\n`;
}

module.exports = { Blocked, readJson, inside, files, fingerprint, canonicalText, validateLintPolicy, findTempChains, selectChangedPackages, requireStableCache, confirmStagedCache, verifyReference, validateAutomationReport, runProcess, junit };
