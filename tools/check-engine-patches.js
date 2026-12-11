'use strict';

const { execFileSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const { existsSync, readFileSync, realpathSync } = require('node:fs');
const path = require('node:path');

function run() {
  if (process.argv.length !== 3) {
    throw new Error('Usage: node tools/check-engine-patches.js "<engine root>"');
  }

  const root = realpathSync.native(process.argv[2]);
  const register = JSON.parse(readFileSync(path.join(__dirname, '../Build/EnginePatches.json'), 'utf8'));
  const build = JSON.parse(readFileSync(path.join(root, 'Engine/Build/Build.version'), 'utf8'));
  const version = [build.MajorVersion, build.MinorVersion, build.PatchVersion].join('.');
  if (version !== register.version) {
    throw new Error(`Engine version ${version} differs from the required ${register.version}.`);
  }

  if (existsSync(path.join(root, 'Engine/Build/InstalledBuild.txt')) &&
      !existsSync(path.join(root, '.git'))) {
    if (build.Changelist !== register.changelist || register.patches.length) {
      throw new Error('Installed engine does not match the unpatched stock build pin.');
    }
    console.log(`Installed build identity matches UE ${version} CL${build.Changelist}. Source-diff check applies to Git engine builds.`);
    return;
  }

  const git = args => execFileSync('git', args, {
    cwd: root, encoding: 'utf8', maxBuffer: 128 * 1024 * 1024, windowsHide: true,
  });
  const gitRoot = realpathSync.native(git(['rev-parse', '--show-toplevel']).trim());
  if (path.relative(root, gitRoot) !== '') {
    throw new Error('Engine root must be the top level of its own Git checkout.');
  }
  const base = git(['rev-parse', '--verify', `refs/tags/${register.sourceTag}^{commit}`]).trim();
  const tracked = git(['diff', '--no-renames', '--name-only', '-z', base, '--']);
  const untracked = git(['ls-files', '--others', '--exclude-standard', '-z']);
  const changes = new Set((tracked + untracked).split('\0').filter(Boolean));
  const registered = new Map();
  const failures = [];

  for (const entry of register.patches) {
    const name = entry.path;
    if (typeof name !== 'string' || !name || path.posix.isAbsolute(name) ||
        path.win32.isAbsolute(name) || name.includes('\\') || path.posix.normalize(name) !== name ||
        name.startsWith('../') || registered.has(name) ||
        !['owner', 'reason', 'removeWhen'].every(key => typeof entry[key] === 'string' && entry[key].trim()) ||
        !(entry.sha256 === null || /^[a-f0-9]{64}$/.test(entry.sha256))) {
      throw new Error(`Invalid or duplicate engine patch entry: ${name}`);
    }
    registered.set(name, entry);
  }

  for (const name of [...changes].sort()) {
    const entry = registered.get(name);
    if (!entry) {
      failures.push(`Unregistered engine difference: ${name}`);
      continue;
    }
    const file = path.join(root, name);
    const actual = existsSync(file)
      ? createHash('sha256').update(readFileSync(file)).digest('hex')
      : null;
    if (entry.sha256 !== actual) failures.push(`Engine patch hash differs: ${name}`);
    registered.delete(name);
  }
  for (const name of registered.keys()) failures.push(`Registered engine patch is absent: ${name}`);
  if (failures.length) throw new Error(failures.join('\n'));
  console.log(`UE ${version} source matches ${register.sourceTag} plus ${changes.size} registered file changes.`);
}

try {
  run();
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
