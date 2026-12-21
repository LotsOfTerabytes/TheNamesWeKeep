'use strict';

const fs = require('node:fs');
const { createHash } = require('node:crypto');
const { readStressWindow } = require('./pacing-stress-window');

const REQUIRED = [
  'Application', 'ProcessID', 'SwapChainAddress', 'SyncInterval',
  'AllowsTearing', 'PresentMode', 'MsBetweenPresents', 'MsUntilDisplayed', 'MsBetweenDisplayChange',
];
const LOSS_COLUMNS = ['EtwEventsLost', 'EtwBuffersLost', 'OverflowedPresents'];
const BAND = { minMs: 32.3, maxMs: 34.3 };
const CLOCK_TOLERANCE_MS = 0.1;

// The pinned console exporter writes one frame per line.
function readRow(line, lineNumber) {
  const field = /(?:"((?:[^"]|"")*)"|([^",]*))(,|$)/y;
  const values = [];
  for (;;) {
    const match = field.exec(line);
    if (!match) throw new Error(`Malformed CSV on line ${lineNumber}`);
    values.push(match[1] === undefined ? match[2] : match[1].replaceAll('""', '"'));
    if (!match[3]) return values;
  }
}

function integer(value, label, minimum = 0) {
  const number = /^\d+$/.test(value) ? Number(value) : NaN;
  if (!Number.isSafeInteger(number) || number < minimum) throw new Error(`Invalid ${label}`);
  return number;
}

function qpc(value, label) {
  if (typeof value !== 'string' || !/^\d{1,20}$/.test(value)) throw new Error(`Invalid ${label}`);
  return BigInt(value);
}

function duration(value, label) {
  const number = /^(?:\d+(?:\.\d*)?|\.\d+)$/.test(value) ? Number(value) : NaN;
  if (!Number.isFinite(number)) throw new Error(`Invalid ${label}`);
  return number;
}

function swapChain(value) {
  if (!/^0x[0-9a-f]{1,16}$/i.test(value)) throw new Error('Invalid swapchain address');
  return `0x${BigInt(value).toString(16)}`;
}

function summarize(intervals) {
  let misses = 0;
  let longestMissRun = 0;
  let missRun = 0;
  let early = 0;
  let over66_7 = 0;
  for (const ms of intervals) {
    if (ms < BAND.minMs || ms > BAND.maxMs) {
      misses++;
      missRun++;
      longestMissRun = Math.max(missRun, longestMissRun);
    } else {
      missRun = 0;
    }
    if (ms < 25) early++;
    if (ms > 66.7) over66_7++;
  }
  const sorted = [...intervals].sort((a, b) => a - b);
  return {
    intervals: sorted.length, misses, longestMissRun, early, over66_7,
    p99Ms: sorted[Math.ceil(sorted.length * 0.99) - 1] ?? null,
    worstMs: sorted.at(-1) ?? null,
  };
}

function measure(rows, startMs, endMs) {
  const intervals = [];
  let clockMismatches = 0;
  for (let i = 1; i < rows.length; i++) {
    const previous = rows[i - 1];
    const current = rows[i];
    // Keep intervals crossing either marker so a boundary hitch cannot disappear.
    if (current.timeMs <= startMs || previous.timeMs >= endMs) continue;
    if (current.intervalMs <= 0 || Math.abs(current.timeMs - previous.timeMs - current.intervalMs) > CLOCK_TOLERANCE_MS) {
      clockMismatches++;
    }
    intervals.push(current.intervalMs);
  }
  const covered = rows.length >= 2 && rows[0].timeMs <= startMs && rows.at(-1).timeMs >= endMs;
  return { ...summarize(intervals), covered, clockMismatches };
}

function analyzePacing(csv, capture) {
  const { executable } = capture;
  if (typeof executable !== 'string' || !executable.trim()) throw new Error('Missing capture executable');
  const pid = integer(capture.processId, 'expected process ID', 1);
  const chain = swapChain(capture.swapChainAddress);
  const frequency = integer(capture.qpcFrequency, 'QPC frequency', 1);
  const start = qpc(capture.startQpc, 'window start QPC');
  const end = qpc(capture.endQpc, 'window end QPC');
  const windowMs = Number(end - start) * 1000 / frequency;
  if (windowMs <= 0) throw new Error('Measurement window must run forward');

  const lines = csv.replace(/^\uFEFF/, '').split(/\r?\n/);
  if (lines.at(-1) === '') lines.pop();
  if (!lines.length) throw new Error('Empty PresentMon CSV');
  const headers = readRow(lines[0], 1);
  const columns = new Map(headers.map((name, index) => [name.toLowerCase(), index]));
  if (columns.size !== headers.length) throw new Error('Duplicate PresentMon column');
  const v1 = columns.has('qpctime') && columns.has('dropped');
  const hybrid = columns.has('timeinqpc') && !columns.has('dropped');
  const missing = REQUIRED.filter(name => !columns.has(name.toLowerCase()));
  if (missing.length || v1 === hybrid) {
    throw new Error(`PresentMon 2.6.1 QPC export with present and display metrics required. Missing: ${missing.join(', ') || 'unambiguous QPC schema'}`);
  }
  const presentRows = [];
  const displayRows = [];
  const modes = new Set();
  const syncIntervals = new Set();
  let otherRows = 0;
  let dropsInWindow = 0;
  let undisplayedRowsInWindow = 0;
  let tearingRowsInWindow = 0;
  let traceLossReported = false;
  const lossCountersAvailable = LOSS_COLUMNS.every(name => columns.has(name.toLowerCase()));
  let lastTick = -1n;
  for (let i = 1; i < lines.length; i++) {
    const values = readRow(lines[i], i + 1);
    if (values.length !== headers.length) throw new Error(`Incorrect field count on line ${i + 1}`);
    const get = name => values[columns.get(name.toLowerCase())];
    for (const name of LOSS_COLUMNS) {
      if (columns.has(name.toLowerCase()) && integer(get(name), name) > 0) traceLossReported = true;
    }
    if (integer(get('ProcessID'), 'CSV process ID', 1) !== pid ||
        get('Application').toLowerCase() !== executable.toLowerCase() ||
        swapChain(get('SwapChainAddress')) !== chain) {
      otherRows++;
      continue;
    }

    const tick = qpc(get(v1 ? 'QPCTime' : 'TimeInQPC'), 'present QPC');
    if (tick <= lastTick) throw new Error(`Non-increasing selected present QPC on line ${i + 1}`);
    lastTick = tick;
    const timeMs = Number(tick - start) * 1000 / frequency;
    const displayLatency = get('MsUntilDisplayed');
    const dropped = v1 ? get('Dropped') : null;
    const undisplayed = v1 ? dropped === '1' : displayLatency === 'NA';
    const allowsTearing = get('AllowsTearing');
    if ((v1 && !['0', '1'].includes(dropped)) || !['0', '1'].includes(allowsTearing)) {
      throw new Error(`Invalid drop or tearing flag on line ${i + 1}`);
    }
    presentRows.push({ timeMs, intervalMs: duration(get('MsBetweenPresents'), 'present interval') });
    if (timeMs >= 0 && timeMs < windowMs) {
      if (dropped === '1') dropsInWindow++;
      if (undisplayed) undisplayedRowsInWindow++;
      if (allowsTearing === '1') tearingRowsInWindow++;
      const syncInterval = get('SyncInterval');
      syncIntervals.add(syncInterval === '-1' ? null : integer(syncInterval, 'sync interval'));
      modes.add(get('PresentMode'));
    }
    if (undisplayed) continue;
    const displayTimeMs = timeMs + duration(displayLatency, 'display latency');
    if (displayRows.length && displayTimeMs <= displayRows.at(-1).timeMs) {
      throw new Error(`Non-increasing selected display time on line ${i + 1}`);
    }
    const displayedInterval = get('MsBetweenDisplayChange');
    displayRows.push({ timeMs: displayTimeMs, intervalMs: hybrid && displayedInterval === 'NA' ?
      0 : duration(displayedInterval, 'display interval') });
  }
  if (!presentRows.length) throw new Error('No frames for the requested executable, PID and swapchain');

  const presents = measure(presentRows, 0, windowMs);
  const display = measure(displayRows, 0, windowMs);
  const complete = presents.covered && display.covered &&
    !presents.clockMismatches && !display.clockMismatches && !traceLossReported;
  return {
    format: v1 ? 'PresentMon 2.6.1 v1 QPC' : 'PresentMon 2.6.1 default QPC',
    qualification: 'not-assessed',
    inputSha256: createHash('sha256').update(csv).digest('hex'),
    headers, executable, pid, swapChainAddress: chain,
    window: { startQpc: start.toString(), endQpc: end.toString(), qpcFrequency: frequency, durationMs: windowMs },
    selectedRows: presentRows.length, otherRows, dropsInWindow: v1 ? dropsInWindow : null,
    undisplayedRowsInWindow, tearingRowsInWindow,
    presentationModes: [...modes], syncIntervals: [...syncIntervals],
    lossCountersAvailable, traceLossReported, complete, presents, display,
    eng03PresentIntervals: complete && windowMs >= 600000 ?
      presents.misses * 100 <= presents.intervals && !presents.early && !presents.over66_7 : null,
    qa01DisplayedCadence: complete ?
      display.misses * 200 <= display.intervals && display.longestMissRun < 2 : null,
  };
}

function readInput(path, maxBytes) {
  if (fs.statSync(path).size > maxBytes) throw new Error(`Input exceeds ${maxBytes} bytes: ${path}`);
  return fs.readFileSync(path, 'utf8');
}

if (require.main === module) {
  try {
    if (![4, 5].includes(process.argv.length)) {
      throw new Error('Usage: node tools/qa/presentmon-pacing.js capture.csv window.json [pacing-stress.log]');
    }
    const [, , csvPath, windowPath, stressPath] = process.argv;
    const csv = readInput(csvPath, 64 * 1024 * 1024);
    const window = readInput(windowPath, 16384);
    const capture = JSON.parse(window.replace(/^\uFEFF/, ''));
    const stress = stressPath && readStressWindow(readInput(stressPath, 16 * 1024 * 1024), capture.qpcFrequency);
    if (stress) {
      for (const marker of ['startQpc', 'endQpc']) {
        if (capture[marker] !== undefined && capture[marker] !== stress[marker]) {
          throw new Error(`Capture sidecar conflicts with stress marker ${marker}`);
        }
        capture[marker] = stress[marker];
      }
    }
    const report = analyzePacing(csv, capture);
    if (stress) report.stress = stress;
    report.windowInputSha256 = createHash('sha256').update(window).digest('hex');
    console.log(JSON.stringify(report, null, 2));
    if (!report.complete || report.eng03PresentIntervals === null) process.exitCode = 2;
    else if (!report.eng03PresentIntervals || !report.qa01DisplayedCadence) process.exitCode = 1;
  } catch (error) {
    console.error(error.message);
    process.exitCode = 2;
  }
}

module.exports = { analyzePacing };
