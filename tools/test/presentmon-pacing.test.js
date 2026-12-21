'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const { analyzePacing } = require('../qa/presentmon-pacing');

const BASE = 90071992547409930n;
const EXE = 'TheNamesWeKeep, Development.exe';
const HEADER = [
  'Application', 'ProcessID', 'SwapChainAddress', 'Runtime', 'SyncInterval', 'PresentFlags', 'Dropped',
  'TimeInSeconds', 'msInPresentAPI', 'msBetweenPresents', 'AllowsTearing', 'PresentMode',
  'msUntilRenderComplete', 'msUntilDisplayed', 'msBetweenDisplayChange', 'msFlipDelay',
  'msUntilRenderStart', 'msGPUActive', 'msSinceInput', 'QPCTime',
];

function capture(intervals, options = {}) {
  let tick = BASE;
  let lastDisplayed = BASE - 33300n;
  const rows = [];
  for (const [index, ms] of [33.3, ...intervals, 33.3].entries()) {
    if (index) tick += BigInt(Math.round(ms * 1000));
    const dropped = options.dropped?.includes(index);
    rows.push([
      `"${EXE}"`, 716, '0x000000000000ABCD', 'DXGI', 2, 0, Number(!!dropped),
      0, 0, ms, 0, 'Composed: Flip', 0, dropped ? 0 : 2,
      dropped ? 0 : Number(tick - lastDisplayed) / 1000, 0, 0, 0, 0, tick,
    ]);
    if (!dropped) lastDisplayed = tick;
  }
  const headers = [...HEADER];
  if (options.mutate) options.mutate(rows, headers);
  const endUs = options.windowUs ?? intervals.reduce((sum, ms) => sum + Math.round(ms * 1000), 0) - 1000;
  return {
    csv: '\uFEFF' + [headers, ...rows].map(row => row.join(',')).join('\r\n') + '\r\n',
    window: {
      executable: EXE, processId: 716, swapChainAddress: '0xabcd', qpcFrequency: 1000000,
      startQpc: (BASE + 2000n).toString(), endQpc: (BASE + BigInt(endUs)).toString(),
    },
  };
}

test('reads pinned v1 headers by name and measures a full 600-second window', () => {
  const { csv, window } = capture(Array(18010).fill(33.333), {
    windowUs: 600002000,
    mutate(rows, headers) {
      const first = [...rows[0]];
      first[1] = 900;
      rows.unshift(first);
      for (const values of [headers, ...rows]) values.reverse();
    },
  });
  const result = analyzePacing(csv, window);
  assert.equal(result.complete, true);
  assert.equal(result.eng03PresentIntervals, true);
  assert.equal(result.qa01DisplayedCadence, true);
  assert.equal(result.otherRows, 1);
  assert.equal(result.window.durationMs, 600000);
  assert.equal(result.presents.p99Ms, 33.333);
  assert.equal(result.qualification, 'not-assessed');
});

test('keeps exact pacing thresholds and counts a hitch across the end marker', () => {
  const intervals = Array(18050).fill(33.333);
  intervals[4] = 32.3;
  intervals[5] = 34.3;
  intervals[6] = 66.7;
  intervals[7] = 25;
  const options = { windowUs: 600002000 };
  const first = capture(intervals, options);
  const clean = analyzePacing(first.csv, first.window);
  assert.equal(clean.eng03PresentIntervals, true);
  assert.equal(clean.presents.misses, 2);
  assert.equal(clean.presents.over66_7, 0);
  assert.equal(clean.presents.early, 0);

  const intoLastFrame = intervals.slice(0, 18000).reduce((sum, ms) => sum + Math.round(ms * 1000), 0);
  intervals[18000] = 66.701;
  intervals[7] = 24.999;
  const second = capture(intervals, { windowUs: intoLastFrame + 1 });
  const bad = analyzePacing(second.csv, second.window);
  assert.equal(bad.eng03PresentIntervals, false);
  assert.equal(bad.presents.early, 1);
  assert.equal(bad.presents.over66_7, 1);
});

test('reports dropped presents separately and keeps consecutive displayed misses', () => {
  const intervals = Array(400).fill(33.3);
  intervals[152] = 50;
  const { csv, window } = capture(intervals, { dropped: [151] });
  const result = analyzePacing(csv, window);
  assert.equal(result.complete, true);
  assert.equal(result.dropsInWindow, 1);
  assert.equal(result.qa01DisplayedCadence, false);
  assert.equal(result.display.longestMissRun, 2);
  assert.equal(result.presents.misses, 1);
  assert.equal(result.eng03PresentIntervals, null);
});

test('uses the inclusive half-percent display limit', () => {
  const intervals = Array(200).fill(33.3);
  intervals[99] = 34.301;
  const exact = capture(intervals, { windowUs: intervals.reduce((total, ms) => total + Math.round(ms * 1000), 0) + 2000 });
  assert.equal(analyzePacing(exact.csv, exact.window).display.intervals, 200);
  assert.equal(analyzePacing(exact.csv, exact.window).qa01DisplayedCadence, true);
  intervals[25] = 34.301;
  const over = capture(intervals);
  assert.equal(analyzePacing(over.csv, over.window).qa01DisplayedCadence, false);
});

test('uses the inclusive 99% present threshold over the full stress duration', () => {
  const intervals = Array(18000).fill(33.333);
  intervals.fill(35, 0, 180);
  const exact = capture(intervals);
  const atLimit = analyzePacing(exact.csv, exact.window);
  assert.equal(atLimit.presents.intervals, 18000);
  assert.equal(atLimit.presents.misses, 180);
  assert.equal(atLimit.eng03PresentIntervals, true);
  intervals[180] = 35;
  const over = capture(intervals);
  assert.equal(analyzePacing(over.csv, over.window).eng03PresentIntervals, false);
});

test('returns incomplete for an uncovered window, omitted presents, or reported ETW loss', () => {
  const intervals = Array(12).fill(33.3);
  const short = capture(intervals, { windowUs: 600002000 });
  assert.equal(analyzePacing(short.csv, short.window).complete, false);
  const omitted = capture(intervals, { mutate: rows => rows.splice(4, 1) });
  const missing = analyzePacing(omitted.csv, omitted.window);
  assert.equal(missing.complete, false);
  assert.equal(missing.presents.clockMismatches, 1);
  assert.equal(missing.qa01DisplayedCadence, null);
  const lost = capture(intervals, { mutate(rows, headers) {
    headers.push('EtwEventsLost', 'EtwBuffersLost', 'OverflowedPresents');
    rows.forEach((row, index) => row.push(index >= 5 ? 1 : 0, 0, 0));
  } });
  const badTrace = analyzePacing(lost.csv, lost.window);
  assert.equal(badTrace.complete, false);
  assert.equal(badTrace.traceLossReported, true);
});

test('rejects missing display tracking, v2 CPU-time substitution, malformed rows, and wrong stream identity', () => {
  const intervals = Array(12).fill(33.3);
  const { csv, window } = capture(intervals);
  assert.throws(() => analyzePacing(csv, { ...window, swapChainAddress: '0x777' }), /No frames/);
  assert.throws(() => analyzePacing(csv.replace('msBetweenDisplayChange', 'CpuTime'), window), /Missing/);
  assert.throws(() => analyzePacing(csv.replace('msBetweenPresents', 'FrameTime'), window), /Missing/);
  const malformed = capture(intervals, { mutate(rows) { rows[3][9] = 'NaN'; } });
  assert.throws(() => analyzePacing(malformed.csv, malformed.window), /Invalid present interval/);
  const duplicate = capture(intervals, { mutate(rows) { rows[3][19] = rows[2][19]; } });
  assert.throws(() => analyzePacing(duplicate.csv, duplicate.window), /Non-increasing selected present QPC/);
  assert.throws(() => analyzePacing(csv.replace(`"${EXE}"`, `"${EXE}`), window), /Malformed CSV/);
});

test('preserves the native unknown sync sentinel and rejects unpopulated ETW columns', () => {
  const intervals = Array(12).fill(33.3);
  const native = capture(intervals, { mutate(rows) { rows.forEach(row => { row[4] = -1; }); } });
  const result = analyzePacing(native.csv, native.window);
  assert.deepEqual(result.syncIntervals, [null]);
  assert.equal(result.lossCountersAvailable, false);
  const incomplete = capture(intervals, { mutate(rows, headers) {
    headers.push('EtwEventsLost', 'EtwBuffersLost', 'OverflowedPresents');
  } });
  assert.throws(() => analyzePacing(incomplete.csv, incomplete.window), /Incorrect field count/);
});

test('default QPC columns use display latency for visibility without inventing a drop count', () => {
  const { csv, window } = capture(Array(30).fill(33.3), {
    dropped: [5],
    mutate(rows, headers) {
      const dropped = headers.indexOf('Dropped');
      const latency = headers.indexOf('msUntilDisplayed');
      const displayed = headers.indexOf('msBetweenDisplayChange');
      headers[headers.indexOf('QPCTime')] = 'TimeInQPC';
      for (const row of rows) {
        if (row[dropped]) row[latency] = row[displayed] = 'NA';
        row.splice(dropped, 1);
      }
      headers.splice(dropped, 1);
    },
  });
  const result = analyzePacing(csv, window);
  assert.equal(result.complete, true);
  assert.equal(result.dropsInWindow, null);
  assert.equal(result.undisplayedRowsInWindow, 1);
  assert.equal(result.display.misses, 1);
});
