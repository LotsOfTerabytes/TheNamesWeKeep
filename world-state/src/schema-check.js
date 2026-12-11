'use strict';
// A small JSON Schema (2020-12 subset) checker, so the reference build needs no packages.
// Supports the keywords our schemas use. Any standard validator (ajv, NJsonSchema, Unreal's
// JSON schema tooling) can check the same files.

const { isDate } = require('./dates');

const typeOf = v => (v === null ? 'null' : Array.isArray(v) ? 'array' : Number.isInteger(v) ? 'integer' : typeof v);
const fits = (t, v) => t === typeOf(v) || (t === 'number' && typeOf(v) === 'integer');
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

function resolve(ref, base, schemas) {
  const [file, frag = ''] = ref.split('#');
  const docName = file || base;
  let node = schemas[docName];
  if (!node) throw new Error(`Unknown schema file '${docName}' in $ref '${ref}'`);
  for (const part of frag.split('/').filter(Boolean)) node = node[part.replace(/~1/g, '/').replace(/~0/g, '~')];
  if (node === undefined) throw new Error(`Unresolvable $ref '${ref}'`);
  return { node, base: docName };
}

function check(schema, v, path, base, schemas, errs) {
  if (schema === true || schema === undefined) return;
  if (schema === false) { errs.push(`${path}: not allowed`); return; }
  if (schema.$ref) { const r = resolve(schema.$ref, base, schemas); check(r.node, v, path, r.base, schemas, errs); }
  if (schema.type) {
    const ts = [].concat(schema.type);
    if (!ts.some(t => fits(t, v))) { errs.push(`${path}: expected ${ts.join(' or ')}, got ${typeOf(v)}`); return; }
  }
  if ('const' in schema && !same(schema.const, v)) errs.push(`${path}: must be ${JSON.stringify(schema.const)}`);
  if (schema.enum && !schema.enum.some(e => same(e, v))) errs.push(`${path}: ${JSON.stringify(v)} is not one of ${schema.enum.map(e => JSON.stringify(e)).join(', ')}`);
  if (typeof v === 'string') {
    if (schema.pattern && !new RegExp(schema.pattern).test(v)) errs.push(`${path}: "${v}" does not match ${schema.pattern}`);
    if (schema.minLength != null && v.length < schema.minLength) errs.push(`${path}: shorter than ${schema.minLength}`);
    if (schema.format === 'date' && !isDate(v)) errs.push(`${path}: "${v}" is not a real YYYY-MM-DD date`);
  }
  if (typeof v === 'number') {
    if (schema.minimum != null && v < schema.minimum) errs.push(`${path}: below ${schema.minimum}`);
    if (schema.maximum != null && v > schema.maximum) errs.push(`${path}: above ${schema.maximum}`);
  }
  if (Array.isArray(v)) {
    if (schema.minItems != null && v.length < schema.minItems) errs.push(`${path}: needs at least ${schema.minItems} items`);
    if (schema.maxItems != null && v.length > schema.maxItems) errs.push(`${path}: at most ${schema.maxItems} items`);
    if (schema.uniqueItems && new Set(v.map(x => JSON.stringify(x))).size !== v.length) errs.push(`${path}: items must be unique`);
    if (schema.items) v.forEach((x, i) => check(schema.items, x, `${path}[${i}]`, base, schemas, errs));
  }
  if (typeOf(v) === 'object') {
    for (const k of schema.required || []) if (!(k in v)) errs.push(`${path}: missing '${k}'`);
    const props = schema.properties || {};
    const pats = Object.entries(schema.patternProperties || {}).map(([p, s]) => [new RegExp(p), s]);
    for (const [k, x] of Object.entries(v)) {
      let known = false;
      if (k in props) { known = true; check(props[k], x, `${path}.${k}`, base, schemas, errs); }
      for (const [re, s] of pats) if (re.test(k)) { known = true; check(s, x, `${path}.${k}`, base, schemas, errs); }
      if (!known && schema.additionalProperties !== undefined) {
        if (schema.additionalProperties === false) errs.push(`${path}: unexpected property '${k}'`);
        else check(schema.additionalProperties, x, `${path}.${k}`, base, schemas, errs);
      }
    }
  }
  for (const s of schema.allOf || []) check(s, v, path, base, schemas, errs);
  if (schema.anyOf) {
    const tries = schema.anyOf.map(s => { const e = []; check(s, v, path, base, schemas, e); return e; });
    if (!tries.some(e => e.length === 0)) {
      const best = tries.reduce((a, b) => (b.length < a.length ? b : a));
      errs.push(`${path}: matches none of the allowed shapes (closest: ${best[0]})`);
    }
  }
  if (schema.oneOf) {
    const ok = schema.oneOf.filter(s => { const e = []; check(s, v, path, base, schemas, e); return e.length === 0; }).length;
    if (ok !== 1) errs.push(`${path}: must match exactly one shape, matched ${ok}`);
  }
  if (schema.not) { const e = []; check(schema.not, v, path, base, schemas, e); if (e.length === 0) errs.push(`${path}: must not match`); }
}

// target: 'file.json' or 'file.json#/$defs/name'
function validate(target, data, schemas) {
  const [file] = target.split('#');
  const r = target.includes('#') ? resolve(target, file, schemas) : { node: schemas[file], base: file };
  if (!r.node) throw new Error(`Unknown schema '${target}'`);
  const errs = [];
  check(r.node, data, '$', r.base, schemas, errs);
  return errs;
}

module.exports = { validate };
