'use strict';
// CI gate for content: schemas plus campaign rules. Exit code 1 on any problem.
const { loadContent } = require('../src/content');

const { content, errors } = loadContent();
if (errors.length) {
  console.error(`${errors.length} content problem${errors.length === 1 ? '' : 's'}:`);
  for (const e of errors) console.error(`  - ${e}`);
  process.exit(1);
}
const req = content.missionList.filter(m => m.required).length;
const variants = [...content.objects.values()].reduce((a, o) => a + o.variants.length, 0);
console.log(`Content ${content.version} OK: ${req} required and ${content.missionList.length - req} optional missions, ${content.facts.size} facts, ${content.flags.size} flags, ${content.objects.size} objects with ${variants} variants.`);
