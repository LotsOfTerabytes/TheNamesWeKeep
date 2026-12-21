'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');
const { validate } = require('../check-module-boundaries');

function fixture(t) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'TNWK-module-test-'));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  return {
    root,
    write(filename, content) {
      const destination = path.join(root, filename);
      fs.mkdirSync(path.dirname(destination), { recursive: true });
      fs.writeFileSync(destination, content);
    },
  };
}

test('allows a dependency through a public project contract', t => {
  const repo = fixture(t);
  repo.write('TNWKCore/TNWKCore.Build.cs', 'PublicDependencyModuleNames.Add("Core");');
  repo.write('TNWKCore/Public/TNWKContract.h', '#pragma once');
  repo.write('TNWKPlatform/TNWKPlatform.Build.cs', 'PrivateDependencyModuleNames.AddRange(new[] { "TNWKCore", "Engine" });');
  repo.write('TNWKPlatform/Private/Platform.cpp', '// #include "TNWKCore/Private/TNWKSecrets.h"\n#include "TNWKContract.h"');
  assert.deepEqual(validate(repo.root), { modules: 2, failures: [] });
});

test('rejects a cross-module cycle and names each participant', t => {
  const repo = fixture(t);
  repo.write('TNWKCore/TNWKCore.Build.cs', 'PublicDependencyModuleNames.Add("TNWKPlatform");');
  repo.write('TNWKPlatform/TNWKPlatform.Build.cs', 'PrivateDependencyModuleNames.AddRange(new string[] { "TNWKCore" });');
  assert.match(validate(repo.root).failures.join('\n'), /Module cycle: TNWKCore -> TNWKPlatform -> TNWKCore/);
});

test('rejects a private include and a private include-path override', t => {
  const repo = fixture(t);
  repo.write('TNWKCore/TNWKCore.Build.cs', '');
  repo.write('TNWKCore/Private/TNWKSecrets.h', '#pragma once');
  repo.write('TNWKPlatform/TNWKPlatform.Build.cs',
    'PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "..", "TNWKCore", "Private"));');
  repo.write('TNWKPlatform/Private/Platform.cpp', '#include "../../TNWKCore/Private/TNWKSecrets.h"');
  const outcome = validate(repo.root).failures.join('\n');
  assert.match(outcome, /TNWKPlatform adds TNWKCore\/Private/);
  assert.match(outcome, /TNWKPlatform includes private header .*TNWKSecrets\.h from TNWKCore/);
});

test('rejects dependency lists mutated outside the supported declaration syntax', t => {
  const repo = fixture(t);
  repo.write('TNWKCore/TNWKCore.Build.cs', 'PrivateDependencyModuleNames = new List<string> { "TNWKPlatform" };');
  repo.write('TNWKPlatform/TNWKPlatform.Build.cs', 'PrivateDependencyModuleNames.Add("TNWKCore");');
  assert.match(validate(repo.root).failures.join('\n'), /TNWKCore: use PrivateDependencyModuleNames only in literal/);
});

test('rejects a macro include while allowing Unreal generated code macros', t => {
  const repo = fixture(t);
  repo.write('TNWKPlatform/TNWKPlatform.Build.cs', '');
  repo.write('TNWKPlatform/Private/Platform.cpp',
    '#define HEADER "../../TNWKCore/Private/Secrets.h"\n#include HEADER\n#include UE_INLINE_GENERATED_CPP_BY_NAME(Platform)');
  const { failures } = validate(repo.root);
  assert.equal(failures.length, 1);
  assert.match(failures[0], /:2: TNWKPlatform must use a literal include path/);
});

test('rejects a runtime dependency on an editor module', t => {
  const repo = fixture(t);
  repo.write('TheNamesWeKeep.uproject', JSON.stringify({ Modules: [
    { Name: 'TNWKPlatform', Type: 'Runtime' }, { Name: 'TNWKEditor', Type: 'Editor' },
  ] }));
  repo.write('Source/TNWKPlatform/TNWKPlatform.Build.cs', 'PrivateDependencyModuleNames.Add("TNWKEditor");');
  repo.write('Source/TNWKEditor/TNWKEditor.Build.cs', '');
  const output = validate(path.join(repo.root, 'Source')).failures.join('\n');
  assert.match(output, /TNWKPlatform is a runtime module and cannot depend on TNWKEditor/);
});
