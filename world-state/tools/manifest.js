'use strict';
// Prints the art variant manifest: every world object, every variant, its asset and when it shows.
// Art builds exactly this list; anything not on it does not need a variant.
const { loadContent } = require('../src/content');
const { condText } = require('./cond-text');

const { content, errors } = loadContent();
if (errors.length) { console.error(errors.join('\n')); process.exit(1); }

console.log('| Object | Zone | Variant | Asset | Shows when |');
console.log('| --- | --- | --- | --- | --- |');
let n = 0;
for (const o of content.objects.values()) {
  for (const v of o.variants) {
    n += 1;
    console.log(`| ${o.id} | ${o.zone} | ${v.id} | ${v.asset} | ${v.when ? condText(v.when) : 'otherwise'} |`);
  }
}
console.log(`\n${content.objects.size} objects, ${n} variants, ${[...content.objects.values()].flatMap(o => o.variants).filter(v => v.asset !== 'none').length} assets to build.`);
