# PresentMon pacing analysis

This offline tool reads the PresentMon 2.6.1 CSV made with `--v1_metrics --qpc_time` or the default export with `--qpc_time`. Use v1 for an explicit dropped-frame count. The default export reports undisplayed rows through its display latency field. The `--v2_metrics` export lacks present-to-present intervals. Retain dropped rows and display tracking. Use the real game PID and a unique trace session. Start recording before the measured window and leave it running after the end marker so both present and display intervals bracket both edges.

Capture with these options without `--track_etw_status`. On offline playback of Intel's published trace, the pinned executable appended ETW counter headers without matching values in v1 and omitted the counters in the default export. Verify event and buffer loss from the capture's independent trace status before sign-off. The analyzer rejects the malformed v1 export and also refuses any well-formed capture CSV that reports loss.

Keep the capture command, console output, executable and capture hashes, benchmark log, fingerprint, driver, effective preset, refresh, power and warm-up record with the evidence. The pinned exporter reports `MsBetweenPresents` for submissions and `MsBetweenDisplayChange` for the preceding displayed frame. The analyzer uses `MsUntilDisplayed` to align display intervals to the same QPC window. [PresentMon 2.6.1 CSV writer](https://github.com/GameTechDev/PresentMon/blob/v2.6.1/PresentMon/CsvOutput.cpp#L141-L188)

Provide the expected game executable, PID, primary swapchain and measurement markers in a JSON sidecar. The QPC values are strings so they retain full integer precision. Use the Windows performance counter frequency from the capture machine. The values below are illustrative.

```json
{
  "executable": "TheNamesWeKeep.exe",
  "processId": 1234,
  "swapChainAddress": "0x123456",
  "qpcFrequency": 10000000,
  "startQpc": "10100000000",
  "endQpc": "16100000000"
}
```

```text
node tools/qa/presentmon-pacing.js capture.csv window.json
node tools/qa/presentmon-pacing.js capture.csv stream.json pacing-stress.log
node --test tools/test/presentmon-pacing.test.js tools/test/pacing-stress-window.test.js
```

For the stress fixture, pass its native log as the third argument. The stream sidecar needs only the executable, PID, swapchain and numeric QPC frequency. The tool derives the window from the fixture's native start QPC and planned duration. It checks that the run finished, every ten-second phase is present in order, the three workload steps repeat, and phase monotonic times agree with their QPC readings. It retains the actual phase anchors in the report. Any explicit sidecar markers must match the derived markers exactly. Keep the source log and GPU CSV to verify load calibration and collect the hardware evidence separately.

The JSON report gives present-to-present and displayed cadence results separately. The ENG-03 stress check requires at least 600 seconds, at least 99% of present intervals within 32.3–34.3 ms, none below 25 ms under the QA early-frame rule, and none above 66.7 ms. The QA-01 display check allows at most 0.5% misses and no consecutive misses. A known ETW loss, missing timestamps, an unbracketed window or a disagreement between timestamps and their interval data invalidates these checks.

Exit status 0 means the supplied sample meets both numerical checks. Status 1 indicates a measured failure. Status 2 means the stress check could not be evaluated or the input did not parse. The report always leaves qualification unassessed. QA verifies the reference machine, warm-up, 600-second workload coverage including phase transitions, and trace provenance before signing off.
