'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const { readStressWindow } = require('../qa/pacing-stress-window');

const RUN = 'AAABBBCCCDDDEEEFFF00011122233344';
const HZ = 10000000;
const START = 90071992547409930n;

function stressLog(seconds) {
  const full = seconds === 600;
  const log = [
    `state=started run=${RUN} mode=${full ? 'full_diagnostic' : 'short_smoke'} planned_seconds=${seconds} start_monotonic_s=12345.0 start_qpc_cycles=${START}`,
  ];
  for (let phase = 0; phase * 10 < seconds; phase++) {
    log.push(`state=phase run=${RUN} phase=${phase} steps=${[8, 48, 144][phase % 3]} planned_monotonic_s=${12345 + phase * 10} applied_monotonic_s=${12345 + phase * 10}.03 applied_qpc_cycles=${START + BigInt(phase * 10 * HZ + 300000)}`);
  }
  log.push(`state=finished run=${RUN} reason=duration_elapsed full_duration=${Number(full)} elapsed_requested_duration=1 samples=896 disjoint_events=0 invalid_samples=0 overflow_samples=0 skipped_phases=0 csv_saved=1`);
  return log.map(line => `[timestamp][ 0]LogTNWKPacingStress: Display: ${line}\r\n`).join('');
}

test('anchors a full stress run with all 60 phases and exact QPC arithmetic', () => {
  const result = readStressWindow(stressLog(600), HZ);
  assert.equal(result.startQpc, START.toString());
  assert.equal(result.endQpc, (START + 600n * BigInt(HZ)).toString());
  assert.equal(result.phases.length, 60);
  assert.equal(result.phases.at(-1).plannedSeconds, 590);
  assert.equal(result.gpuHistoryComplete, true);
});

test('retains the short run duration and distinguishes GPU sample loss', () => {
  const report = readStressWindow(stressLog(30).replace('overflow_samples=0', 'overflow_samples=1'), HZ);
  assert.equal(report.plannedSeconds, 30);
  assert.equal(report.phases.length, 3);
  assert.equal(report.gpuHistoryComplete, false);
});

test('rejects aborted, truncated, misordered, duplicate and clock-inconsistent stress logs', () => {
  const log = stressLog(30);
  assert.throws(() => readStressWindow(log.replace('duration_elapsed', 'travel'), HZ), /stopped early/);
  assert.throws(() => readStressWindow(log.replace(/^.*state=phase.* phase=1 .*\r?\n/m, ''), HZ), /number of stress phases/);
  assert.throws(() => readStressWindow(log.replace('phase=1 ', 'phase=2 '), HZ), /phase order/);
  assert.throws(() => readStressWindow(log + log, HZ), /number of stress phases/);
  assert.throws(() => readStressWindow(log, HZ * 2), /clock anchors/);
});
