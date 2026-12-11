'use strict';
// Writes the golden save for the first playable slice (P01, P02, C1_01 with the wages kept).
// Golden saves are permanent: every later build must load them. Never regenerate one that
// has shipped; add a new file instead.
// Usage: node tools/make-fixture.js [--force]

const fs = require('fs');
const path = require('path');
const { loadContent } = require('../src/content');
const { makeSave } = require('../src/save');
const { runCampaign } = require('../test/helpers');

const out = path.join(__dirname, '..', 'fixtures', 'saves', 'v1', 'slice-wages-kept.json');
if (fs.existsSync(out) && !process.argv.includes('--force')) {
  console.log(`${path.relative(process.cwd(), out)} exists; golden saves are not regenerated (use --force only before it ships).`);
  process.exit(0);
}
const { content, errors } = loadContent();
if (errors.length) { console.error(errors.join('\n')); process.exit(1); }

const w = runCampaign(content, {
  stopAfter: 'C1_01',
  choices: { 'c1_01.wage_packets': 'kept' },
  during: { 'C1_01:stop_coach': x => x.recordConduct({ act: 'rob', victim: { class: 'security' }, zone: 'valley', witnesses: ['coach_guard', 'coach_driver'], identified: 'description' }) }
});
const save = makeSave(w, {
  build: 'reference-0.1.0',
  savedAt: '2026-12-09T12:00:00.000Z',
  playSeconds: 3120,
  physical: {
    player: { zone: 'mercy', position: [412.5, 88.0, 1203.25] },
    entities: {
      'horse.amos': { coat: 'bay', markings: 'left hind sock', tack: 'work saddle, rope halter', bond: 2, health: 1 },
      'prop.table': { state: 'shimmed', zone: 'mercy' }
    }
  }
});
fs.mkdirSync(path.dirname(out), { recursive: true });
fs.writeFileSync(out, `${JSON.stringify(save, null, 2)}\n`);
console.log(`wrote ${path.relative(process.cwd(), out)}: ${save.journal.length} events, ${save.checksum}`);
