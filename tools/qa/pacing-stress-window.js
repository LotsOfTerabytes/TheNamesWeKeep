'use strict';

const { createHash } = require('node:crypto');

const PHASE_SECONDS = 10;
const CLOCK_TOLERANCE_SECONDS = 0.01;

function field(line, name, pattern) {
  const match = line.match(new RegExp(`(?:^| )${name}=(${pattern})(?= |$)`));
  if (!match) throw new Error(`Missing or invalid stress field ${name}`);
  return match[1];
}

const integer = (line, name) => Number(field(line, name, '\\d{1,9}'));
const decimal = (line, name) => Number(field(line, name, '\\d+(?:\\.\\d+)?'));
const ticks = (line, name) => BigInt(field(line, name, '\\d{1,20}'));
const word = (line, name) => field(line, name, '[^ ]+');

function readStressWindow(log, qpcFrequency) {
  if (!Number.isSafeInteger(qpcFrequency) || qpcFrequency <= 0) throw new Error('Invalid QPC frequency');
  const entries = [...log.matchAll(/LogTNWKPacingStress: Display: (state=(?:started|phase|finished) .+)$/gm)];
  const messages = entries.map(entry => entry[1].trimEnd());
  const start = messages[0];
  const finish = messages.at(-1);
  if (!start?.startsWith('state=started ') || !finish?.startsWith('state=finished ')) {
    throw new Error('Expected one complete pacing stress run');
  }
  const run = field(start, 'run', '[0-9A-Fa-f]{32}');
  const seconds = integer(start, 'planned_seconds');
  const full = seconds === 600;
  const mode = word(start, 'mode');
  if (!seconds || seconds > 600 || mode !== (full ? 'full_diagnostic' : 'short_smoke')) {
    throw new Error('Unexpected stress duration or run mode');
  }
  if (word(finish, 'run') !== run || word(finish, 'reason') !== 'duration_elapsed' ||
      integer(finish, 'elapsed_requested_duration') !== 1 || integer(finish, 'full_duration') !== Number(full) ||
      integer(finish, 'skipped_phases') !== 0) {
    throw new Error('Stress run stopped early or skipped a phase');
  }

  const startTick = ticks(start, 'start_qpc_cycles');
  const startSeconds = decimal(start, 'start_monotonic_s');
  const phaseLines = messages.slice(1, -1);
  if (phaseLines.length !== Math.ceil(seconds / PHASE_SECONDS)) throw new Error('Incorrect number of stress phases');
  let previousTick = startTick - 1n;
  const phases = phaseLines.map((line, index) => {
    if (!line.startsWith('state=phase ') || word(line, 'run') !== run || integer(line, 'phase') !== index) {
      throw new Error(`Wrong stress run or phase order at phase ${index}`);
    }
    const steps = integer(line, 'steps');
    const planned = decimal(line, 'planned_monotonic_s') - startSeconds;
    const applied = decimal(line, 'applied_monotonic_s') - startSeconds;
    const appliedTick = ticks(line, 'applied_qpc_cycles');
    const elapsedQpc = Number(appliedTick - startTick) / qpcFrequency;
    if (steps < 1 || steps > 256 || Math.abs(planned - index * PHASE_SECONDS) > CLOCK_TOLERANCE_SECONDS ||
        applied < planned || applied >= Math.min(planned + PHASE_SECONDS, seconds) ||
        appliedTick < startTick || appliedTick <= previousTick ||
        Math.abs(elapsedQpc - applied) > CLOCK_TOLERANCE_SECONDS) {
      throw new Error(`Inconsistent workload or clock anchors at stress phase ${index}`);
    }
    previousTick = appliedTick;
    return { index, steps, plannedSeconds: index * PHASE_SECONDS, appliedQpc: appliedTick.toString() };
  });
  const bands = phases.slice(0, 3).map(phase => phase.steps);
  if (bands.some((step, index) => index > 0 && step <= bands[index - 1]) ||
      phases.some(phase => phase.steps !== bands[phase.index % 3])) {
    throw new Error('Stress workload bands must repeat in ascending order');
  }

  return {
    run, mode, plannedSeconds: seconds,
    startQpc: startTick.toString(),
    endQpc: (startTick + BigInt(seconds) * BigInt(qpcFrequency)).toString(),
    phases,
    gpuHistoryComplete: integer(finish, 'csv_saved') === 1 && integer(finish, 'samples') > 0 &&
      integer(finish, 'disjoint_events') === 0 && integer(finish, 'overflow_samples') === 0 &&
      integer(finish, 'invalid_samples') === 0,
    logSha256: createHash('sha256').update(log).digest('hex'),
  };
}

module.exports = { readStressWindow };
