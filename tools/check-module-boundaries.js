'use strict';

const { existsSync, readFileSync, readdirSync } = require('node:fs');
const path = require('node:path');

const dependencyLists = [
  'PublicDependencyModuleNames',
  'PrivateDependencyModuleNames',
  'PublicIncludePathModuleNames',
  'PrivateIncludePathModuleNames',
  'DynamicallyLoadedModuleNames',
  'CircularlyReferencedDependentModules',
];
const codeFile = /\.(?:c|cc|cpp|cxx|h|hh|hpp|inl|ipp)$/i;
const stringLiteral = /"(?:[^"\\\r\n]|\\.)*"/g;

function filesIn(directory) {
  return readdirSync(directory, { withFileTypes: true }).flatMap(entry => {
    const filename = path.join(directory, entry.name);
    if (entry.isDirectory()) return filesIn(filename);
    return entry.isFile() ? [filename] : [];
  });
}

function stripComments(source) {
  return source.replace(/"(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|\/\*[\s\S]*?\*\/|\/\/[^\r\n]*/g,
    token => token.startsWith('/') ? token.replace(/[^\r\n]/g, ' ') : token);
}

function dependencyNames(rules, moduleName, failures) {
  const names = new Set();
  const withoutStrings = rules.replace(stringLiteral, literal => ' '.repeat(literal.length));
  for (const list of dependencyLists) {
    const uses = new RegExp(`\\b${list}\\s*\\.\\s*(\\w+)\\s*\\(([^;]*)\\)\\s*;`, 'g');
    const references = [...withoutStrings.matchAll(new RegExp(`\\b${list}\\b`, 'g'))];
    const declarations = [...rules.matchAll(uses)].filter(match =>
      withoutStrings.slice(match.index, match.index + list.length) === list);
    if (references.length !== declarations.length) {
      failures.push(`${moduleName}: use ${list} only in literal Add or AddRange declarations.`);
    }
    for (const [, method, argument] of declarations) {
      const literals = argument.match(stringLiteral) ?? [];
      const remainder = argument.replace(stringLiteral, '""');
      const literalArray = /^\s*(?:new\s*(?:string\s*)?\[\s*\]\s*)?\{\s*(?:""\s*,\s*)*(?:""\s*)?\}\s*$/;
      const collection = /^\s*\[\s*(?:""\s*,\s*)*(?:""\s*)?\]\s*$/;
      const simpleLiteral = method === 'Add' && remainder.trim() === '""';
      const simpleArray = method === 'AddRange' && (literalArray.test(remainder) || collection.test(remainder));
      if (!simpleLiteral && !simpleArray) {
        failures.push(`${moduleName}: declare ${list} with literal Add or AddRange entries.`);
      }
      if (list === 'CircularlyReferencedDependentModules' && literals.length) {
        failures.push(`${moduleName}: explicit circular dependencies are forbidden (${literals.join(', ')}).`);
      }
      for (const literal of literals) {
        const name = literal.slice(1, -1);
        if (/^[A-Za-z_][A-Za-z0-9_]*$/.test(name)) {
          names.add(name.toLowerCase());
        } else {
          failures.push(`${moduleName}: ${list} must name modules directly without escapes or interpolation.`);
        }
      }
    }
  }
  return names;
}

function checkCycles(modules, edges, failures) {
  const visited = new Set();
  const active = new Set();
  const stack = [];

  function visit(name) {
    if (active.has(name)) {
      const cycle = [...stack.slice(stack.indexOf(name)), name];
      failures.push(`Module cycle: ${cycle.map(member => modules.get(member).name).join(' -> ')}.`);
      return;
    }
    if (visited.has(name)) return;
    visited.add(name);
    active.add(name);
    stack.push(name);
    for (const next of edges.get(name)) visit(next);
    stack.pop();
    active.delete(name);
  }

  for (const name of modules.keys()) visit(name);
}

function normalize(relativeName) {
  return path.posix.normalize(relativeName.replace(/\\/g, '/')).toLowerCase();
}

function checkPrivateHeaders(sourceDirectory, modules, failures) {
  const byPath = new Map();
  const bySuffix = new Map();
  for (const module of modules.values()) {
    for (const file of module.headers) {
      const moduleRelative = normalize(path.relative(module.directory, file));
      if (!moduleRelative.startsWith('private/')) continue;
      byPath.set(normalize(path.relative(sourceDirectory, file)), module.name);
      const parts = moduleRelative.slice('private/'.length).split('/');
      for (let index = 0; index < parts.length; index += 1) {
        const suffix = parts.slice(index).join('/');
        if (!bySuffix.has(suffix)) bySuffix.set(suffix, new Set());
        bySuffix.get(suffix).add(module.name);
      }
    }
  }

  for (const module of modules.values()) {
    for (const file of module.sources) {
      const lines = stripComments(readFileSync(file, 'utf8')).split(/\r?\n/);
      for (const [index, line] of lines.entries()) {
        if (!/^\s*#\s*(?:include|import)\b/.test(line)) continue;
        const include = /^\s*#\s*(?:include|import)\s*[<"]([^>"]+)[>"]/.exec(line);
        if (!include) {
          if (!/^\s*#\s*include\s+UE_INLINE_GENERATED_CPP_BY_NAME\(\w+\)\s*$/.test(line)) {
            failures.push(`${path.relative(sourceDirectory, file)}:${index + 1}: ${module.name} must use a literal include path.`);
          }
          continue;
        }
        const target = normalize(include[1]);
        const localPath = path.resolve(path.dirname(file), target);
        const directOwner = byPath.get(normalize(path.relative(sourceDirectory, localPath))) ??
          byPath.get(target.replace(/^source\//, ''));
        const namedOwner = /(?:^|\/)([^/]+)\/private\//.exec(target)?.[1];
        const namedModule = namedOwner && modules.get(namedOwner);
        const candidates = bySuffix.get(target);
        const localExists = module.paths.has(normalize(path.relative(module.directory, localPath))) ||
          ['public', 'private'].some(dir => module.paths.has(`${dir}/${target}`));
        const owners = directOwner ? [directOwner] : namedModule ? [namedModule.name] :
          localExists || !candidates ? [] : [...candidates].filter(owner => owner !== module.name);
        for (const owner of owners) {
          if (owner === module.name) continue;
          const location = path.relative(sourceDirectory, file);
          failures.push(`${location}:${index + 1}: ${module.name} includes private header ${include[1]} from ${owner}; use its public contract.`);
        }
      }
    }
  }
}

function validate(sourceDirectory) {
  const rulesFiles = filesIn(sourceDirectory).filter(name => name.endsWith('.Build.cs')).sort();
  if (rulesFiles.length === 0) throw new Error(`No module Build.cs files in ${sourceDirectory}.`);
  const modules = new Map();
  const failures = [];
  const descriptorPath = path.join(path.dirname(sourceDirectory), 'TheNamesWeKeep.uproject');
  const moduleTypes = new Map(existsSync(descriptorPath) ?
    JSON.parse(readFileSync(descriptorPath, 'utf8')).Modules.map(module => [module.Name.toLowerCase(), module.Type]) : []);
  for (const rulesFile of rulesFiles) {
    const name = path.basename(rulesFile, '.Build.cs');
    const key = name.toLowerCase();
    if (modules.has(key)) throw new Error(`Duplicate Build.cs module name: ${name}.`);
    const directory = path.dirname(rulesFile);
    const sources = filesIn(directory).filter(file => codeFile.test(file));
    const paths = new Set(sources.map(file => normalize(path.relative(directory, file))));
    const headers = sources.filter(file => /\.(?:h|hh|hpp|inl|ipp)$/i.test(file));
    const rules = stripComments(readFileSync(rulesFile, 'utf8'));
    modules.set(key, { name, directory, sources, paths, headers, rules });
  }

  const edges = new Map();
  for (const [key, module] of modules) {
    const dependencies = dependencyNames(module.rules, module.name, failures);
    const projectDependencies = [...dependencies].filter(dep => modules.has(dep));
    edges.set(key, projectDependencies);
    if (moduleTypes.get(key)?.startsWith('Runtime')) {
      for (const dependency of projectDependencies) {
        if (/^(?:Editor|Developer|Program)/.test(moduleTypes.get(dependency) ?? '')) {
          failures.push(`${module.name} is a runtime module and cannot depend on ${modules.get(dependency).name}.`);
        }
      }
    }
    const includeCalls = /\b(?:Public|Private|PublicSystem)IncludePaths\s*\.\s*Add(?:Range)?\s*\(([^;]*)\)\s*;/g;
    for (const [, argument] of module.rules.matchAll(includeCalls)) {
      const parts = (argument.match(stringLiteral) ?? []).map(literal => literal.slice(1, -1)).join('/');
      const foreign = /(?:^|\/)([^/]+)\/private(?:\/|$)/gi;
      for (const [, target] of parts.replace(/\\+/g, '/').matchAll(foreign)) {
        const owner = modules.get(target.toLowerCase());
        if (owner && owner.name !== module.name) {
          failures.push(`${module.name} adds ${owner.name}/Private to its Build.cs include paths.`);
        }
      }
    }
  }

  checkCycles(modules, edges, failures);
  checkPrivateHeaders(sourceDirectory, modules, failures);
  return { modules: modules.size, failures };
}

if (require.main === module) {
  try {
    const result = validate(path.resolve(__dirname, '../Source'));
    if (result.failures.length) throw new Error(result.failures.join('\n'));
    console.log(`${result.modules} project modules passed dependency and private-header checks.`);
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}

module.exports = { validate };
